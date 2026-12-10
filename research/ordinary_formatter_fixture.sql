CREATE TABLE qgis_test.research_formatter_lookup (id integer PRIMARY KEY, label text NOT NULL);
INSERT INTO qgis_test.research_formatter_lookup
SELECT n, 'label_' || n FROM generate_series(1, 10000) AS n;
ANALYZE qgis_test.research_formatter_lookup;
