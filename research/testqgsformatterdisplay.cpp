// Research-only normal display-label and layer lifecycle test.
#include "qgsapplication.h"
#include "qgsdatasourceuri.h"
#include "qgseditorwidgetsetup.h"
#include "qgsproject.h"
#include "qgsrelation.h"
#include "qgsrelationmanager.h"
#include "qgsvectorlayer.h"
#include "qgsvectordataprovider.h"
#include "qgsvaluerelationfieldformatter.h"
#include "qgsrelationreferencefieldformatter.h"
#include "qgstest.h"

#include <QElapsedTimer>
#include <QDebug>

using namespace Qt::StringLiterals;

class TestQgsFormatterDisplay : public QObject
{
  Q_OBJECT
private slots:
  void initTestCase()
  {
    QgsApplication::init();
    QgsApplication::initQgis();
  }
  void cleanupTestCase()
  {
    QgsApplication::exitQgis();
  }
  void cleanup()
  {
    QgsProject::instance()->removeAllMapLayers();
  }
  void testDisplay_data()
  {
    QTest::addColumn<bool>( "postgres" );
    QTest::addColumn<int>( "size" );
    QTest::newRow( "memory" ) << false << 3;
    QTest::newRow( "postgres" ) << true << 3;
  }
  void testDisplay()
  {
    QFETCH( bool, postgres );
    QFETCH( int, size );
    QgsProject *project = QgsProject::instance();
    auto *source = new QgsVectorLayer( u"None?field=fk:integer"_s, u"ordinary_source"_s, u"memory"_s );
    project->addMapLayer( source );
    QVERIFY( source->isValid() );

    QgsVectorLayer *dictionary = nullptr;
    if ( postgres )
    {
      QgsDataSourceUri uri( u"service=qgis_test"_s );
      uri.setDataSource( u"qgis_test"_s, u"research_formatter_lookup"_s, QString(), u"id <= %1"_s.arg( size ), u"id"_s );
      dictionary = new QgsVectorLayer( uri.uri( false ), u"ordinary_dictionary"_s, u"postgres"_s );
      project->addMapLayer( dictionary );
      QVERIFY( dictionary->isValid() );
    }
    else
    {
      dictionary = new QgsVectorLayer( u"None?field=id:integer&field=label:string"_s, u"ordinary_dictionary"_s, u"memory"_s );
      project->addMapLayer( dictionary );
      QVERIFY( dictionary->isValid() );
      QgsFeatureList rows;
      for ( int i = 1; i <= size; ++i )
      {
        QgsFeature feature( dictionary->fields() );
        feature.setAttribute( u"id"_s, i );
        feature.setAttribute( u"label"_s, u"label_%1"_s.arg( i ) );
        rows.append( feature );
      }
      QVERIFY( dictionary->dataProvider()->addFeatures( rows ) );
      dictionary->updateFields();
    }
    QCOMPARE( dictionary->featureCount(), static_cast<long long>( size ) );
    auto *labels = new QgsVectorLayer( u"None?field=id:integer&field=label:string"_s, u"display_labels"_s, u"memory"_s );
    project->addMapLayer( labels );
    QVERIFY( labels->isValid() );
    QgsFeatureList labelRows;
    for ( int i = 1; i <= size; ++i )
    {
      QgsFeature feature( labels->fields() );
      feature.setAttribute( u"id"_s, i );
      feature.setAttribute( u"label"_s, u"label_%1"_s.arg( i ) );
      labelRows.append( feature );
    }
    QVERIFY( labels->dataProvider()->addFeatures( labelRows ) );
    labels->updateFields();
    dictionary->setEditorWidgetSetup( dictionary->fields().indexOf( u"id"_s ),
      QgsEditorWidgetSetup( u"ValueRelation"_s, { { u"Layer"_s, labels->id() }, { u"Key"_s, u"id"_s }, { u"Value"_s, u"label"_s } } ) );
    dictionary->setDisplayExpression( u"represent_value(\"id\")"_s );
    QgsRelation relation;
    relation.setId( u"ordinary_lookup"_s );
    relation.setName( u"ordinary_lookup"_s );
    relation.setReferencingLayer( source->id() );
    relation.setReferencedLayer( dictionary->id() );
    relation.addFieldPair( u"fk"_s, u"id"_s );
    QVERIFY( relation.isValid() );
    project->relationManager()->addRelation( relation );

    const QVariantMap vrConfig { { u"Layer"_s, dictionary->id() }, { u"Key"_s, u"id"_s }, { u"Value"_s, u"label"_s } };
    const QVariantMap rrConfig { { u"Relation"_s, relation.id() } };
    const QgsValueRelationFieldFormatter vr;
    const QgsRelationReferenceFieldFormatter rr;

    qint64 vrNs = 0;
    qint64 rrNs = 0;
    constexpr int rounds = 3;
    for ( int i = 0; i <= rounds; ++i )
    {
      QElapsedTimer timer;
      timer.start();
      const QVariant vc = vr.createCache( source, 0, vrConfig );
      const qint64 v = timer.nsecsElapsed();
      timer.restart();
      const QVariant rc = rr.createCache( source, 0, rrConfig );
      const qint64 r = timer.nsecsElapsed();
      if ( i > 0 )
      {
        vrNs += v;
        rrNs += r;
      }
      QCOMPARE( vc.value<QgsValueRelationFieldFormatter::ValueRelationCache>().size(), static_cast<qsizetype>( size ) );
      const auto map = rc.value<QMap<QVariant, QString>>();
      QCOMPARE( map.size(), static_cast<qsizetype>( size ) );
      for ( const int key : { 1, size / 2, size } )
      {
        const QString expected = u"label_%1"_s.arg( key );
        QCOMPARE( vr.representValue( source, 0, vrConfig, vc, key ), expected );
        QCOMPARE( rr.representValue( source, 0, rrConfig, rc, key ), expected );
      }
      QCOMPARE( vr.representValue( source, 0, vrConfig, vc, QVariant() ), QgsApplication::nullRepresentation() );
      QCOMPARE( vr.representValue( source, 0, vrConfig, vc, size + 1 ), u"(%1)"_s.arg( size + 1 ) );
      QVERIFY( rr.representValue( source, 0, rrConfig, rc, QVariant() ).isEmpty() );
      QVERIFY( rr.representValue( source, 0, rrConfig, rc, size + 1 ).isEmpty() );
    }
    qInfo().noquote() << "ORDINARY_METRIC" << ( postgres ? "postgres" : "memory" ) << size << rounds << vrNs / rounds << rrNs / rounds;
    QCOMPARE( dictionary->featureCount(), static_cast<long long>( size ) );
    project->removeAllMapLayers();
    QVERIFY( project->mapLayers().isEmpty() );
  }
};

QGSTEST_MAIN( TestQgsFormatterDisplay )
#include "testqgsformatterdisplay.moc"
