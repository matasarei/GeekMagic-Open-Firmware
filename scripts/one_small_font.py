# Keeps the 5 x 7 letters of the display library in the program once instead of three times, which saves 2.5 KB.
import os

from SCons.Script import DefaultEnvironment

env = DefaultEnvironment()
env.Append(CXXFLAGS=["-include", os.path.join(env.subst("$PROJECT_DIR"), "include", "display", "small_font.h")])
