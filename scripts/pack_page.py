# Packs web/settings.html into the program with gzip, which saves 3.6 KB. Every browser unpacks it by itself.
import gzip
import os

from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
project = env.subst("$PROJECT_DIR")
target = os.path.join(project, "include", "clock", "settings_page.h")

with open(os.path.join(project, "web", "settings.html"), "rb") as page:
    packed = gzip.compress(page.read(), 9, mtime=0)

text = "// Made by scripts/pack_page.py from web/settings.html, do not edit.\n#pragma once\n\n#include <Arduino.h>\n\n"
text += "static const uint8_t SETTINGS_PAGE[] PROGMEM = {" + ",".join(map(str, packed)) + "};\n"

old = open(target, encoding="utf-8").read() if os.path.exists(target) else ""
if text != old:
    with open(target, "w", encoding="utf-8") as header:
        header.write(text)
