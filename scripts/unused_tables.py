# The display library keeps 6.8 KB of video colour tables in memory. Nothing here plays video, but the linker cannot
# drop them because a virtual function mentions them. Move them to flash, where they cost no memory.
# Do not call drawYCbCrBitmap or write*YCbCr*: the chip cannot read these tables from flash.
import glob
import os
import subprocess

from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
TABLES = ["Y2I16", "CR2R16", "CR2G16", "CB2G16", "CB2B16", "CLIPR", "CLIPG", "CLIPB", "CLIPRBE", "CLIPGBE", "CLIPBBE"]


def move_tables(target, source, env):
    libraries = glob.glob(os.path.join(env.subst("$BUILD_DIR"), "lib*", "libGFX Library for Arduino.a"))
    if len(libraries) != 1:
        raise RuntimeError("unused_tables.py: the display library was not found")
    args = [env.subst("$OBJCOPY")]
    for table in TABLES:
        args += ["--rename-section", f".rodata._ZL{len(table)}{table}=.irom0.text.{table},alloc,load,readonly,data"]
    subprocess.check_call(args + libraries, env=env["ENV"])


env.AddPreAction("$BUILD_DIR/${PROGNAME}.elf", move_tables)
