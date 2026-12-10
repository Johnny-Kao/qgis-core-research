# Preferred research candidate: A1

Status: preferred candidate; not approved for staging or upstream submission.

A1 is the single-line ValueRelation request configuration change already exercised by the T2/T3/T4 candidate matrix. Keep existing selection, filtering, ordering, and cache display behavior unchanged. No TEKSI changes.

Evidence:
- T3: https://github.com/Johnny-Kao/qgis-core-research/actions/runs/48489476804 — all eight native suites per variant passed, including PostgreSQL.
- T4: https://github.com/Johnny-Kao/qgis-core-research/actions/runs/48500846050 — all twenty ordinary workload scenarios across five variants passed. A1 modifies one production line. At 10000 PostgreSQL rows, cache creation means were 14.81 and 15.91 ms, peak RSS 145.9 MiB; baseline 15.44 and 16.37 ms, 145.0 MiB. Single runner, no significance claim.

Open acceptance gates: direct evidence of the original failure being resolved, connection lifecycle verification, and upstream style/current-base QC. Existing compatibility and benchmark passes are not proof of defect resolution. Retain alternatives as research references; do not promote or open upstream issues/PRs without explicit approval.
