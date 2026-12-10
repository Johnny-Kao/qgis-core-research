"""Apply independent, research-only cursor lifetime candidates to pinned QGIS source."""
import argparse
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("candidate", choices=["baseline", "A-close", "B-operations"])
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

  const QgsPostgresResult result( PQexec( u"SELECT 1 FROM pg_catalog.pg_cursors WHERE name = %1"_s.arg( quotedValue( cursorName ) ), true, false ) );
  return result.PQresultStatus() == PGRES_TUPLES_OK && result.PQntuples() == 0;
}

bool QgsPostgresConn::closeCursor( const QString &cursorName )""")
replace(paths[1], '  if ( !LoggedPQexecNR( u"QgsPostgresConn"_s, u"CLOSE %1%2"_s.arg( cursorName, postStr ) ) )',
        '  if ( transactionCursorMissing( cursorName ) )\n'
        '    return true;\n\n'
        '  if ( !LoggedPQexecNR( u"QgsPostgresConn"_s, u"CLOSE %1%2"_s.arg( cursorName, postStr ) ) )')

if args.candidate == "B-operations":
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
