# Independent QGIS 4.4.0 source overlay

This directory contains the three relevant QGIS PostgreSQL provider source files, copied from upstream QGIS commit `07cadf6f102c52615dc1e9d66c024da370365889` with the original copyright/license notices intact. See [upstream source](https://github.com/qgis/QGIS/tree/07cadf6f102c52615dc1e9d66c024da370365889) and COPYING. This is an independently maintained source overlay, not an official QGIS release or upstream contribution. The remaining QGIS source is obtained from the exact upstream commit during validation. No packaged Desktop build is supplied.

## Selected correction

The checked-in source is candidate B, previously validated by [run 48662320451](https://github.com/Johnny-Kao/qgis-core-research/actions/runs/48662320451). The independent verification workflow builds baseline and the actual checked-in overlay using the pinned upstream source; it does not generate the fix through the candidate script. Expected scope: three provider files, +31/-1 lines. Regression and benchmark cases are unchanged. TEKSI integration and Desktop packaging are not yet validated. The original TEKSI #1260 failure has not been established as the same defect.
