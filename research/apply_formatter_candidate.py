"""Apply isolated defensive formatter candidates to a disposable upstream checkout."""
import subprocess
import sys
from pathlib import Path

ROOT = Path("src/core/fieldformatter")
VALUE = ROOT / "qgsvaluerelationfieldformatter.cpp"
RELATION = ROOT / "qgsrelationreferencefieldformatter.cpp"


def replace_once(path, old, new):
    source = path.read_text()
    if source.count(old) != 1:
        raise RuntimeError(f"Unexpected source contract: {path}")
    path.write_text(source.replace(old, new, 1))


def mark_request(path, anchor):
    replace_once(path, anchor, anchor + "\n  request.setRequestMayBeNested( true );")


def apply(candidate):
    subprocess.run(["git", "restore", "--", str(VALUE), str(RELATION)], check=True)
    if candidate in {"A1", "A3"}:
        mark_request(VALUE, "  QgsFeatureRequest request;\n\n  request.setFlags( Qgis::FeatureRequestFlag::NoGeometry );")
    if candidate in {"A2", "A3"}:
        mark_request(RELATION, "  QgsFeatureRequest request;\n  request.setFlags( Qgis::FeatureRequestFlag::NoGeometry );\n  QgsAttributeList requiredAttributes = qgis::setToList( expr.referencedAttributeIndexes( referencedLayer->fields() ) );")
    if candidate == "C":
        replace_once(
            RELATION,
            "  while ( iterator.nextFeature( feature ) )\n  {\n    context.setFeature( feature );",
            "  QList<QgsFeature> features;\n  while ( iterator.nextFeature( feature ) )\n  {\n    features.append( feature );\n  }\n  iterator.close();\n\n  for ( const QgsFeature &feature : std::as_const( features ) )\n  {\n    context.setFeature( feature );",
        )


if __name__ == "__main__":
    candidate = sys.argv[1]
    if candidate not in {"baseline", "A1", "A2", "A3", "C"}:
        raise ValueError(candidate)
    apply(candidate)
