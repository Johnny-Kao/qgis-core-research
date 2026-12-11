# qgis-core-research
Independent QGIS core correctness and regression research

## Independent PostgreSQL cursor lifecycle research

Decision: retain B-operations as the preferred research candidate for a separately maintained QGIS build. No QGIS upstream submission is planned. The upstream source is fetched at the exact QGIS 4.4.0 commit `07cadf6f102c52615dc1e9d66c024da370365889` in an isolated CI checkout; copying the entire upstream repository into this branch is unnecessary. The source delta is preserved in [the candidate script](research/apply_cursor_candidate.py).

Final comparison: [GC 48662320451](https://github.com/Johnny-Kao/qgis-core-research/actions/runs/48662320451), research HEAD `9634dcedea321da96f45825ca7339012581caa05`. B and C passed 42 lifecycle cases and six benchmark cases each, plus selected upstream PostgreSQL compatibility suites. B changes three files (+31/-1 lines), versus C (+44/-2 lines). C saves one database query per measured read but adds shared cursor state; B is preferred for maintainability.

### TEKSI integration boundary

The original TEKSI #1260 split failure has not been reproduced in the normal split matrix (48/48 passed); the independent QGIS transaction integrity defect was reproduced separately. A passing core regression does not establish that TEKSI #1260 is fixed.

For independent use, TEKSI must run against a compatible QGIS build containing the selected change. The existing native test build is not a deployable QGIS Desktop package. Before operational use, validate the complete Desktop/Python build with the official TEKSI project and an isolated PUM/PostGIS database, including reach and catchment editing, commit/rollback, topology and ordinary GUI behavior. Preserve the upstream license and corresponding source requirements for any distribution. No changes to upstream repositories or existing TEKSI PRs. No deployment or integration sign-off is claimed.
