"""Run Lua 5.4 checks against a clean, disposable copy of the project data."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import shutil
import re

from lupa.lua54 import LuaRuntime

ROOT = Path(__file__).resolve().parents[1]


def main():
    scripts = ROOT / "src" / "lua"
    names = {p.name for p in scripts.glob("*.lua")}
    files = [*scripts.glob("*.lua"), ROOT / "src" / "bootstrap.lua"]
    lua = LuaRuntime()
    parse = lua.eval("function(src, name) assert(load(src,name)) end")
    for script in files:
        code = script.read_text(encoding="utf8")
        parse(code, script.name)
        for ref in re.findall(r'[\w-]+\.lua', code):
            target = 'wing-trial.lua' if ref == '-trial.lua' else ref
            if target not in names:
                raise ValueError(f"{script.name} -> {target} not found")
    print(f"Compiled {len(files)} Lua scripts, checked references", flush=True)
    original = Path.cwd()
    with TemporaryDirectory(prefix="solo-tdm-") as tmp:
        for path in [*scripts.glob("*.lua"), *ROOT.glob("config/*.ini"),
                     ROOT / "data" / "catalog.tsv", *ROOT.glob("tests/check-*.lua")]:
            shutil.copyfile(path, Path(tmp) / path.name)
        try:
            os.chdir(tmp)
            for suite in sorted((ROOT / "tests").glob("check-*.lua")):
                # One interpreter per suite. No mock or hook survives the test.
                run = LuaRuntime().eval("function(path) return assert(loadfile(path))() end")
                result = run(suite.name)
                if suite.name == "check-weapons.lua":
                    if result[:3] != (47, 141, 105):
                        raise ValueError(f"Unexpected catalog: {result}")
                print(f"{suite.name} passed", flush=True)
        finally:
            os.chdir(original)


if __name__ == "__main__":
    main()
