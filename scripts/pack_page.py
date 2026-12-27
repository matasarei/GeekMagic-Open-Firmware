# Packs the pages from web/ into the program with gzip, which saves two thirds. Every browser unpacks them by itself.
import gzip
import os

from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
project = env.subst("$PROJECT_DIR")

for name in ["settings", "gallery"]:
    target = os.path.join(project, "include", "clock", f"{name}_page.h")
    with open(os.path.join(project, "web", f"{name}.html"), "rb") as page:
        packed = gzip.compress(page.read(), 9, mtime=0)

    text = f"// Made by scripts/pack_page.py from web/{name}.html, do not edit.\n#pragma once\n\n#include <Arduino.h>\n\n"
    text += f"static const uint8_t {name.upper()}_PAGE[] PROGMEM = {{" + ",".join(map(str, packed)) + "};\n"

    old = open(target, encoding="utf-8").read() if os.path.exists(target) else ""
    if text != old:
        with open(target, "w", encoding="utf-8") as header:
            header.write(text)
