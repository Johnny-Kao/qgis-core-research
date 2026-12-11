#!/usr/bin/env bash
set -euo pipefail
root=/root/QGIS
cd "$root"
git config --global --add safe.directory "$root"
test "$(git rev-parse HEAD)" = 07cadf6f102c52615dc1e9d66c024da370365889
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq postgresql-client openjdk-8-jre python3-pytest python3-geoalchemy2 python3-sqlalchemy python3-networkx python3-requests python3-psycopg || {
  apt-get install -y -qq postgresql-client openjdk-8-jre python3-pytest python3-geoalchemy2 python3-sqlalchemy python3-networkx python3-requests
  python3 -m pip install --break-system-packages 'psycopg>=3.1.18,<4.0.0'
}
export QT_QPA_PLATFORM=offscreen
export XDG_RUNTIME_DIR=/tmp/qgis-runtime
mkdir -p "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
export PGSERVICE=pg_tww PGSERVICEFILE=/tmp/teksi-pg-service.conf PGHOST=db PGUSER=postgres PGPASSWORD=postgres PGDATABASE=tww
printf '[pg_tww]\nhost=db\nport=5432\ndbname=tww\nuser=postgres\npassword=postgres\n' > "$PGSERVICEFILE"
export PYTHONPATH=/opt/qgis-independent/share/qgis/python:/opt/qgis-independent/share/qgis/python/plugins:/usr/src/plugin
export QGIS_PREFIX_PATH=/opt/qgis-independent
export LD_LIBRARY_PATH=/opt/qgis-independent/lib
export LANG=C.UTF-8
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_INSTALL_PREFIX=/opt/qgis-independent -DSIP_GLOBAL_INSTALL=OFF \
  -DUSE_ALTERNATE_LINKER=mold -DENABLE_UNITY_BUILDS=ON -DENABLE_TESTS=OFF \
  -DWITH_DESKTOP=OFF -DWITH_GUI=ON -DWITH_ANALYSIS=ON -DWITH_BINDINGS=ON -DWITH_PYTHON=ON \
  -DWITH_QGIS_PROCESS=OFF -DWITH_3D=OFF -DWITH_QUICK=OFF -DWITH_GRASS7=OFF -DWITH_GRASS8=OFF \
  -DWITH_PDAL=OFF -DWITH_SERVER=OFF -DWITH_HANA=OFF -DWITH_ORACLE=OFF \
  -DWITH_QTWEBENGINE=OFF -DWITH_INTERNAL_SPATIALINDEX=ON -DPUSH_TO_CDASH=OFF \
  > /results/configure.log 2>&1 || { tail -n 100 /results/configure.log; exit 1; }
cmake --build build --parallel 2 > /results/build-baseline.log 2>&1 || { tail -n 100 /results/build-baseline.log; exit 1; }
cmake --install build > /results/install-baseline.log 2>&1 || { tail -n 100 /results/install-baseline.log; exit 1; }
# Installed bindings may use the system site directory, but must use only the
# independently built native libraries and provider from this prefix.
test -f /opt/qgis-independent/lib/qgis/plugins/libprovider_postgres.so
python3 -c 'from qgis.core import Qgis; from qgis.testing import start_app; from qgis.gui import QgsMapCanvas; import qgis._core; a=start_app(); print(Qgis.QGIS_VERSION, qgis._core.__file__, a.prefixPath(), a.pluginPath()); assert Qgis.QGIS_VERSION.startswith("4.4.0"); assert a.pluginPath().startswith("/opt/qgis-independent/")' > /results/runtime-baseline.log 2>&1 || { cat /results/runtime-baseline.log; exit 1; }
sha256sum /opt/qgis-independent/lib/qgis/plugins/libprovider_postgres.so > /results/baseline-provider.sha256
