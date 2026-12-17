project = "LFDS"
author = "Basil Aljamal"
copyright = "2026, Basil Aljamal"

from pathlib import Path

extensions = ["breathe"]
root_doc = "index"
exclude_patterns = ["build"]
html_theme = "alabaster"

breathe_projects = {
    "LFDS": str(Path(__file__).resolve().parents[1] / "build" / "doxygen" / "xml")
}
breathe_default_project = "LFDS"
breathe_domain_by_extension = {"c": "c", "h": "c"}
