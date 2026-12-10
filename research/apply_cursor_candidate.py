"""Apply independent, research-only cursor lifetime candidates to pinned QGIS source."""
import argparse
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("candidate", choices=["baseline", "A-close", "B-operations", "C-first-use"])
args = parser.parse_args()
root = Path.cwd()
base = "src/providers/postgres/"
paths = [base + x for x in ("qgspostgresconn.h", "qgspostgresconn.cpp", "qgspostgresfeatureiterator.cpp")]
subprocess.run(["git", "restore", "--source=HEAD", "--", *paths], check=True)
if args.candidate == "baseline":
    raise SystemExit(0)

def replace(path, old, new):
    p = root / path
    text = p.read_text()
    if text.count(old) != 1:
        raise RuntimeError(f"Expected one source match in {path}: {old!r}")
    p.write_text(text.replace(old, new, 1))

# Check the server-owned cursor catalog on the original session, under the same
# recursive connection lock. Only a confirmed absent cursor is a no-op.
# A failed probe and other SQL failures retain the original error path.
replace(paths[0], "    bool closeCursor( const QString &cursorName );",
        "    bool closeCursor( const QString &cursorName );\n"
        "    bool transactionCursorMissing( const QString &cursorName );")

replace(paths[1], "bool QgsPostgresConn::closeCursor( const QString &cursorName )",
"""bool QgsPostgresConn::transactionCursorMissing( const QString &cursorName )
{
  QMutexLocker locker( &mLock );
  if ( !mTransaction || ::PQtransactionStatus( mConn ) != PQTRANS_INTRANS )
    return false;

  QgsPostgresResult result( PQexec( u"SELECT 1 FROM pg_catalog.pg_cursors WHERE name = %1"_s.arg( quotedValue( cursorName ) ), true, false ) );
  return result.PQresultStatus() == PGRES_TUPLES_OK && result.PQntuples() == 0;
}

bool QgsPostgresConn::closeCursor( const QString &cursorName )""")
replace(paths[1], '  if ( !LoggedPQexecNR( u"QgsPostgresConn"_s, u"CLOSE %1%2"_s.arg( cursorName, postStr ) ) )',
        '  if ( transactionCursorMissing( cursorName ) )\n'
        '    return true;\n\n'
        '  if ( !LoggedPQexecNR( u"QgsPostgresConn"_s, u"CLOSE %1%2"_s.arg( cursorName, postStr ) ) )')

if args.candidate in ("B-operations", "C-first-use"):
    replace(paths[2], "      lock();\n\n      QgsDatabaseQueryLogWrapper logWrapper { fetch,",
            "      lock();\n"
            "      if ( mConn->transactionCursorMissing( mCursorName ) )\n"
            "      {\n"
            "        unlock();\n"
            "        close();\n"
            "        return false;\n"
            "      }\n\n"
            "      QgsDatabaseQueryLogWrapper logWrapper { fetch,")
    replace(paths[2], '  mConn->LoggedPQexecNR( "QgsPostgresFeatureIterator", u"move absolute 0 in %1"_s.arg( mCursorName ) );',
            '  lock();\n'
            '  if ( mConn->transactionCursorMissing( mCursorName ) )\n'
            '  {\n'
            '    unlock();\n'
            '    close();\n'
            '    return false;\n'
            '  }\n'
            '  const bool success = mConn->LoggedPQexecNR( "QgsPostgresFeatureIterator", u"move absolute 0 in %1"_s.arg( mCursorName ) );\n'
            '  unlock();\n'
            '  if ( !success )\n'
            '    return false;')


if args.candidate == "C-first-use":
    # A successful DECLARE proves existence only until the next SQL operation.
    # Invalidate before every execution path, including prepare/async queries.
    # Do not assume a particular savepoint entry point or cache across FETCH.
    replace(paths[0], "    int mOpenCursors = 0;",
            "    int mOpenCursors = 0;\n"
            "    mutable QString mJustDeclaredTransactionCursor;")
    replace(paths[1], '  return LoggedPQexecNR( "QgsPostgresConn", u"%1DECLARE %2 BINARY CURSOR%3 FOR %4"_s.arg( preStr, cursorName, !mTransaction ? QString() : u" WITH HOLD"_s, sql ) );',
            '  const bool success = LoggedPQexecNR( "QgsPostgresConn", u"%1DECLARE %2 BINARY CURSOR%3 FOR %4"_s.arg( preStr, cursorName, !mTransaction ? QString() : u" WITH HOLD"_s, sql ) );\n'
            '  if ( success && mTransaction && ::PQtransactionStatus( mConn ) == PQTRANS_INTRANS )\n'
            '    mJustDeclaredTransactionCursor = cursorName;\n'
            '  return success;')
    replace(paths[1],
            '  QgsPostgresResult result( PQexec( u"SELECT 1 FROM pg_catalog.pg_cursors WHERE name = %1"_s.arg( quotedValue( cursorName ) ), true, false ) );',
            '  if ( mJustDeclaredTransactionCursor == cursorName )\n'
            '    return false;\n\n'
            '  QgsPostgresResult result( PQexec( u"SELECT 1 FROM pg_catalog.pg_cursors WHERE name = %1"_s.arg( quotedValue( cursorName ) ), true, false ) );')
    for signature in [
        "PGresult *QgsPostgresConn::PQexec( const QString &query, bool logError, bool retry, const QString &originatorClass, const QString &queryOrigin ) const",
        "PGresult *QgsPostgresConn::PQprepare( const QString &stmtName, const QString &query, int nParams, const Oid *paramTypes, const QString &originatorClass, const QString &queryOrigin )",
        "PGresult *QgsPostgresConn::PQexecPrepared( const QString &stmtName, const QStringList &params, const QString &originatorClass, const QString &queryOrigin )",
        "int QgsPostgresConn::PQsendQuery( const QString &query )",
        "void QgsPostgresConn::PQfinish()",
    ]:
        old = signature + "\n{\n  QMutexLocker locker( &mLock );"
        replace(paths[1], old, old + "\n  mJustDeclaredTransactionCursor.clear();")
