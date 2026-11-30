"""Discover the local scripts explicitly installed for the Python GUI plugin."""

import importlib.util
from pathlib import Path
import sys
import traceback

from wrsr_gui import log


def load_mods():
    scripts = Path(__file__).resolve().parent.parent / "python-mods"
    if not scripts.is_dir():
        log("no python-mods directory")
        return
    # Imports within a mod can resolve its sibling helpers from this directory.
    sys.path.append(str(scripts))
    for index, source in enumerate(sorted(scripts.glob("*.py"))):
        if source.name.startswith("_"):
            continue
        name = f"_wrsr_gui_mod_{index}"
        try:
            spec = importlib.util.spec_from_file_location(name, source)
            module = importlib.util.module_from_spec(spec)
            sys.modules[name] = module
            spec.loader.exec_module(module)
            log(f"loaded {source.name}")
        except BaseException:
            log(f"loading {source.name}: {traceback.format_exc()}")


load_mods()
