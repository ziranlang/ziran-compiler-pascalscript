#!/usr/bin/env python3
"""Build the Pascal Script frontend archive using this compiler's exact shared headers."""

from pathlib import Path

ROOT = Path(__file__).resolve().parent
COMPILER = ROOT.parents[1]
NAME = "pascalscript"
DISPLAY_NAME = "Pascal Script"
SOURCE_ENDINGS = (".ps", ".script")
CASE_INSENSITIVE_ENDINGS = True
CORE_CONTRACT = 2
MAKE_PREFIX = "PASCALSCRIPT_FRONTEND"
ARCHIVE = "libziran-pascalscript.a"
UNITS = ("ps_lexer.c", "ps_bindings.c", "parser.c")
GUEST_SOURCES = ()
EXPORTS = ("pascalscript_language", "ps_bindings_load", "ps_lex")
REQUIRES = ("typescript",)
PORTABLE_REQUIRES = REQUIRES
USES_TREE = True
USES_JVM = False
FIXTURES = (
    ("pascal-flow", "tests/flow.ps", lambda p, o: "cleanup\n4\n"),
    ("pascal-classes", "tests/classes.ps", lambda p, o: "42\n41\nchild\nbase\nnil\n"),
    ("pascal-pointers", "tests/pointers.ps", lambda p, o: "empty\n42/42\n42\n"),
    ("pascal-units", "tests/unit-main.ps", lambda p, o: "init\n42\nfinish\n"),
    ("pascalscript-frontend", "tests/loops.ps", lambda p, o: "sum=14, fact=120\n-2/-1\n"),
)


if __name__ == "__main__":
    tools = COMPILER / "tools/frontend_package.py"
    loader = {"__name__": "frontend_package", "__file__": str(tools)}
    exec(compile(tools.read_bytes(), str(tools), "exec"), loader)
    loader["package_main"](ROOT, __doc__)
