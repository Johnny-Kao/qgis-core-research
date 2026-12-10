-- Disposable synthetic fixtures. Recreate independently for each candidate.
DROP TABLE IF EXISTS qgis_test.research_tx_a, qgis_test.research_tx_b;
CREATE TABLE qgis_test.research_tx_a (id integer PRIMARY KEY, label text NOT NULL, geom geometry(LineString,2056) NOT NULL);
INSERT INTO qgis_test.research_tx_a SELECT i, 'original', ST_MakeLine(ST_SetSRID(ST_MakePoint(2600000,1200000+i),2056),ST_SetSRID(ST_MakePoint(2600100,1200000+i),2056)) FROM generate_series(1,2501) i;
CREATE TABLE qgis_test.research_tx_b (LIKE qgis_test.research_tx_a INCLUDING ALL);
INSERT INTO qgis_test.research_tx_b SELECT * FROM qgis_test.research_tx_a;
