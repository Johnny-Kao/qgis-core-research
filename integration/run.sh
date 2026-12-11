#!/usr/bin/env bash
set -euo pipefail
export QT_QPA_PLATFORM=offscreen XDG_RUNTIME_DIR=/tmp/qgis-runtime
export PGSERVICE=pg_tww PGSERVICEFILE=/tmp/teksi-pg-service.conf PGHOST=db PGUSER=postgres PGPASSWORD=postgres PGDATABASE=tww
export QGIS_PREFIX_PATH=/opt/qgis-independent
export PYTHONPATH=/opt/qgis-independent/share/qgis/python:/opt/qgis-independent/share/qgis/python/plugins:/usr/src/plugin
export LD_LIBRARY_PATH=/opt/qgis-independent/lib
export LANG=C.UTF-8
variant="$1"
cd /root/QGIS
if [ "$variant" = fixed ]; then
  for f in qgspostgresconn.h qgspostgresconn.cpp qgspostgresfeatureiterator.cpp; do
    cp "/overlay/$f" "src/providers/postgres/$f"
    cmp "/overlay/$f" "src/providers/postgres/$f"
  done
  git diff --check -- src/providers/postgres
  git diff --stat -- src/providers/postgres > /results/fixed-diff-stat.txt
  cmake --build build --parallel 2 --target provider_postgres > /results/build-fixed.log 2>&1 || { tail -n 100 /results/build-fixed.log; exit 1; }
  cmake --install build > /results/install-fixed.log 2>&1 || { tail -n 100 /results/install-fixed.log; exit 1; }
fi
sha256sum /opt/qgis-independent/lib/qgis/plugins/libprovider_postgres.so > "/results/$variant-provider.sha256"
if [ "$variant" = fixed ]; then
  test "$(cut -d ' ' -f 1 /results/baseline-provider.sha256)" != "$(cut -d ' ' -f 1 /results/fixed-provider.sha256)"
fi
python3 -c 'from qgis.core import Qgis,QgsProviderRegistry; from qgis.testing import start_app; import qgis._core; a=start_app(); print(Qgis.QGIS_VERSION, qgis._core.__file__, a.prefixPath(), a.pluginPath()); assert a.pluginPath().startswith("/opt/qgis-independent/"); assert "postgres" in QgsProviderRegistry.instance().providerList()' > "/results/$variant-runtime.log" 2>&1
cd /usr/src/plugin
# Use the unchanged existing ordinary PostGIS controls and native TEKSI
# project tests together. Fixtures are recreated before each variant.
set +e
python3 -m pytest -v -s -c pytest.ini tests/qgis/test_issue1260_edit_lifecycle.py tests/qgis/test_issue1260_integration.py > "/results/$variant-pytest.log" 2>&1
rc=$?
set -e
echo "$rc" > "/results/$variant-pytest.rc"
tail -n 75 "/results/$variant-pytest.log"
if [ "$variant" = fixed ]; then exit "$rc"; fi
