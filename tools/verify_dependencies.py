"""Offline source/package audit. Does not compile or launch the game."""
from pathlib import Path
import hashlib
import json
import re
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parents[1]
game = root / "BaseProject_SE/SimpleGame"
project = ET.parse(game / "SimpleGame.vcxproj").getroot()
ns = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
inputs = project.findall("m:ItemGroup/m:ClCompile", ns)
for item in inputs:
    path = game / item.attrib["Include"].replace("\\", "/")
    assert path.is_file(), f"Missing source: {path}"
for group in project.findall("m:ItemDefinitionGroup", ns):
    definitions = group.find("m:ClCompile/m:PreprocessorDefinitions", ns).text
    assert "GLEW_STATIC" in definitions and "_GLFW_WIN32" in definitions
    libraries = group.find("m:Link/m:AdditionalDependencies", ns).text
    assert "freeglut" not in libraries and "glew32" not in libraries

manifest = json.loads((root / "third_party/SHA256.json").read_text(encoding="utf-8"))
for name, expected in manifest.items():
    assert hashlib.sha256((root / name).read_bytes()).hexdigest() == expected, name
assert (game / "Dependencies/glew.h").read_bytes() == (
    root / "third_party/glew-2.1.0/include/GL/glew.h"
).read_bytes()
cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
for path in game.glob("*.cpp"):
    assert not re.search(r"\b(?:glut\w*|GLUT_\w*)", path.read_text(encoding="utf-8-sig")), path
for item in inputs:
    name = item.attrib["Include"]
    if not name.startswith("..") and name != "stdafx.cpp":
        assert '${GAME_DIR}/' + name in cmake, f"CMake source missing: {name}"
for character in ["warden", "survivor", "guard", "administrator", "infected", "spitter"]:
    for clip, count in {"idle": 6, "walk": 12, "run": 10, "attack": 8, "hit": 4}.items():
        for frame in range(count):
            path = game / f"Assets/Models/{character}_{clip}_{frame}.obj"
            assert path.is_file(), f"Missing animation: {path}"
print(f"PASS: {len(inputs)} compilation inputs, {len(manifest)} dependency/font hashes, "
      "static linking, matching GLEW headers, CMake source list, 240 animation frames, no GLUT calls.")
