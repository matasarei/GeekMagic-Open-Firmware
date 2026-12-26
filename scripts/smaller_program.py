# Leaves out code that this firmware never runs, so that an update still fits beside the running program.
#
# 1. The framework links the float parts of printf and scanf even when nobody prints a float. Without them %f prints
#    nothing: use String(value, digits) instead.
# 2. The display library keeps 6.8 KB of video colour tables. Nothing here plays video, but the linker cannot drop them
#    because one virtual function uses them. Make that function weak, so the empty one in DisplayManager.cpp replaces it.
import glob
import os
import subprocess

from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
FUNCTION = "_ZN15Arduino_DataBus16writeYCbCrPixelsEPhS0_S0_tt"


flags = env["LINKFLAGS"]
for symbol in ["_printf_float", "_scanf_float"]:
    at = flags.index(symbol)
    if flags[at - 1] != "-u":
        raise RuntimeError("smaller_program.py: the linker flags look different")
    del flags[at - 1 : at + 1]
env.Replace(LINKFLAGS=flags)


def weaken_function(target, source, env):
    libraries = glob.glob(os.path.join(env.subst("$BUILD_DIR"), "lib*", "libGFX Library for Arduino.a"))
    if len(libraries) != 1:
        raise RuntimeError("smaller_program.py: the display library was not found")
    subprocess.check_call([env.subst("$OBJCOPY"), f"--weaken-symbol={FUNCTION}"] + libraries, env=env["ENV"])


env.AddPreAction("$BUILD_DIR/${PROGNAME}.elf", weaken_function)


def check_size(target, source, env):
    """The update page keeps one block free, so two copies of the program and that block must fit into 1 MB."""
    size = os.path.getsize(str(target[0]))
    if size > 520192:
        raise RuntimeError(f"smaller_program.py: {size} bytes, but only 520192 can be installed over Wi-Fi")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", check_size)
