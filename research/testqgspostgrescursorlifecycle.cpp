// Research-only native regression: pending edits must survive an unrelated undo.
#include "qgsapplication.h"
#include "qgsdatasourceuri.h"
#include "qgsdbquerylog.h"
#include "qgsfeaturerequest.h"
#include "qgsfeature.h"
#include "qgsfeatureiterator.h"
#include "qgsproject.h"
#include "qgsvectorlayer.h"
#include "qgsvectordataprovider.h"
#include "qgstest.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <algorithm>
#include <QUndoStack>
#include <memory>

using namespace Qt::StringLiterals;

class TestQgsPostgresCursorLifecycle : public QObject
{
  Q_OBJECT
private slots:
  void initTestCase()
  {
    QgsApplication::init();
    QgsApplication::initQgis();
  }

  void cleanup()
  {
    QgsProject::instance()->clear();
  }

  void cleanupTestCase()
  {
    QgsApplication::exitQgis();
  }

  void testLifecycle_data()
  {
    QTest::addColumn<int>( "mode" );
    QTest::addColumn<QString>( "reader" );
    QTest::addColumn<bool>( "commit" );
    QTest::addColumn<int>( "fid" );
    int fid = 1;
    for ( int mode = 0; mode < 3; ++mode )
      for ( const QString &reader : { u"none"_s, u"finished"_s, u"close"_s, u"fetch"_s, u"rewind"_s, u"layer-rewind"_s, u"older"_s } )
        for ( const bool commit : { false, true } )
        {
          const QByteArray name = u"%1-%2-%3"_s.arg( mode ).arg( reader ).arg( commit ? u"commit"_s : u"rollback"_s ).toUtf8();
          QTest::newRow( name.constData() ) << mode << reader << commit << fid;
          fid += 2;
        }
  }

  void testLifecycle()
  {
    QFETCH( int, mode );
    QFETCH( QString, reader );
    QFETCH( bool, commit );
    QFETCH( int, fid );

    const Qgis::TransactionMode modes[] = {
      Qgis::TransactionMode::Disabled,
      Qgis::TransactionMode::AutomaticGroups,
      Qgis::TransactionMode::BufferedGroups
    };
    auto *project = QgsProject::instance();
    project->setTransactionMode( modes[mode] );
    auto makeLayer = []( const QString &table )
    {
      QgsDataSourceUri uri( u"service=qgis_test"_s );
      uri.setDataSource( u"qgis_test"_s, table, u"geom"_s, QString(), u"id"_s );
      return new QgsVectorLayer( uri.uri( false ), table, u"postgres"_s );
    };
    auto *a = makeLayer( u"research_tx_a"_s );
    auto *b = makeLayer( u"research_tx_b"_s );
    project->addMapLayers( { a, b } );
    QVERIFY( a->isValid() );
    QVERIFY( b->isValid() );
    std::unique_ptr<QgsVectorLayer> observer( makeLayer( u"research_tx_a"_s ) );
    QVERIFY( observer->isValid() );
    auto label = []( QgsVectorLayer *layer, QgsFeatureId id )
    {
      return layer->getFeature( id ).attribute( u"label"_s ).toString();
    };
    auto edit = [&]( QgsFeatureId id, const QString &value )
    {
      a->beginEditCommand( u"Research edit"_s );
      const bool ok = a->changeAttributeValue( id, a->fields().indexOf( u"label"_s ), value );
      if ( ok )
        a->endEditCommand();
      else
        a->destroyEditCommand();
      return ok;
    };
    QCOMPARE( label( observer.get(), fid ), u"original"_s );
    QCOMPARE( label( observer.get(), fid + 1 ), u"original"_s );
    QVERIFY( a->startEditing() );
    QVERIFY( edit( fid, u"pending"_s ) );
    QgsFeatureIterator iterator;
    QgsFeature feature;
    if ( reader == u"older"_s )
    {
      iterator = a->getFeatures();
      QVERIFY( iterator.nextFeature( feature ) );
    }
    QVERIFY( edit( fid + 1, u"second"_s ) );
    QCOMPARE( label( observer.get(), fid ), u"original"_s );
    if ( reader != u"none"_s && reader != u"older"_s )
    {
      iterator = reader == u"rewind"_s ? a->dataProvider()->getFeatures() : a->getFeatures();
      QVERIFY( iterator.nextFeature( feature ) );
      if ( reader == u"finished"_s )
        iterator.close();
    }
    a->undoStack()->undo();
    if ( reader == u"fetch"_s || reader == u"older"_s )
    {
      int rows = 1;
      while ( iterator.nextFeature( feature ) )
        ++rows;
      qInfo() << "ITERATOR_ROWS" << reader << rows;
      if ( reader == u"older"_s )
        QCOMPARE( rows, 2501 );
    }
    bool rewound = false;
    if ( reader == u"rewind"_s || reader == u"layer-rewind"_s )
    {
      rewound = iterator.rewind();
      qInfo() << "REWIND" << reader << rewound;
      // The vector-layer wrapper currently ignores the provider return value.
      // Keep this observation separate from the provider transaction contract.
    }
    iterator.close();

    // The first edit predates the savepoint for the second edit.
    QCOMPARE( label( a, fid ), u"pending"_s );
    QCOMPARE( label( a, fid + 1 ), u"original"_s );
    QCOMPARE( label( observer.get(), fid ), u"original"_s );
    QCOMPARE( label( observer.get(), fid + 1 ), u"original"_s );
    a->undoStack()->redo();
    QCOMPARE( label( a, fid ), u"pending"_s );
    QCOMPARE( label( a, fid + 1 ), u"second"_s );
    QCOMPARE( label( observer.get(), fid ), u"original"_s );
    QCOMPARE( label( observer.get(), fid + 1 ), u"original"_s );
    QElapsedTimer timer;
    timer.start();
    auto fresh = b->getFeatures();
    int rows = 0;
    while ( fresh.nextFeature( feature ) )
      ++rows;
    fresh.close();
    QCOMPARE( rows, 2501 );
    qInfo() << "FRESH_READ_NS" << mode << reader << timer.nsecsElapsed();
    if ( commit )
    {
      QVERIFY( a->commitChanges() );
      QCOMPARE( label( observer.get(), fid ), u"pending"_s );
      QCOMPARE( label( observer.get(), fid + 1 ), u"second"_s );
    }
    else
    {
      QVERIFY( a->rollBack() );
      QCOMPARE( label( observer.get(), fid ), u"original"_s );
      QCOMPARE( label( observer.get(), fid + 1 ), u"original"_s );
    }
    if ( reader == u"rewind"_s )
      QCOMPARE( rewound, mode != 1 );
  }
  void benchmarkReads_data()
  {
    QTest::addColumn<int>( "mode" );
    QTest::addColumn<int>( "limit" );
    for ( int mode = 0; mode < 3; ++mode )
      for ( const int limit : { 20, 2501 } )
        QTest::newRow( u"%1-%2"_s.arg( mode ).arg( limit ).toUtf8().constData() ) << mode << limit;
  }

  void benchmarkReads()
  {
    QFETCH( int, mode );
    QFETCH( int, limit );
    const Qgis::TransactionMode modes[] = {
      Qgis::TransactionMode::Disabled,
      Qgis::TransactionMode::AutomaticGroups,
      Qgis::TransactionMode::BufferedGroups
    };
    auto *project = QgsProject::instance();
    project->setTransactionMode( modes[mode] );
    QgsDataSourceUri uri( u"service=qgis_test"_s );
    uri.setDataSource( u"qgis_test"_s, u"research_tx_b"_s, u"geom"_s, QString(), u"id"_s );
    auto *layer = new QgsVectorLayer( uri.uri( false ), u"benchmark"_s, u"postgres"_s );
    project->addMapLayer( layer );
    QVERIFY( layer->isValid() );
    QVERIFY( layer->startEditing() );
    auto read = [&]()
    {
      QgsFeatureRequest request;
      request.setLimit( limit );
      auto it = layer->dataProvider()->getFeatures( request );
      QgsFeature f;
      int rows = 0;
      while ( it.nextFeature( f ) )
        ++rows;
      it.close();
      return rows;
    };
    for ( int i = 0; i < 3; ++i )
      QCOMPARE( read(), limit );

    // Measure timing without query logging, then count the same read workload.
    QList<qint64> times;
    for ( int i = 0; i < 30; ++i )
    {
      QElapsedTimer timer;
      timer.start();
      const int rows = read();
      times.append( timer.nsecsElapsed() );
      QCOMPARE( rows, limit );
    }
    std::sort( times.begin(), times.end() );
    int probes = 0;
    int queries = 0;
    int totalRows = 0;
    auto *logger = QgsApplication::databaseQueryLog();
    const auto connection = QObject::connect( logger, &QgsDatabaseQueryLog::queryStarted, this,
      [&]( const QgsDatabaseQueryLogEntry &entry )
      {
        if ( entry.provider == u"postgres"_s )
        {
          ++queries;
          if ( entry.query.contains( u"pg_catalog.pg_cursors"_s, Qt::CaseInsensitive ) )
            ++probes;
        }
      } );
    QgsDatabaseQueryLog::setEnabled( true );
    for ( int i = 0; i < 10; ++i )
      totalRows += read();
    QgsDatabaseQueryLog::setEnabled( false );
    QCoreApplication::sendPostedEvents( logger, QEvent::MetaCall );
    QObject::disconnect( connection );
    QCOMPARE( totalRows, 10 * limit );
    QVERIFY( queries > 0 );
    qInfo() << "CURSOR_BENCH" << mode << limit << "median_ns" << ( times[14] + times[15] ) / 2
            << "p95_ns" << times[28] << "queries_10" << queries << "probes_10" << probes;
    QVERIFY( layer->rollBack() );
  }

};

QGSTEST_MAIN( TestQgsPostgresCursorLifecycle )
#include "testqgspostgrescursorlifecycle.moc"
