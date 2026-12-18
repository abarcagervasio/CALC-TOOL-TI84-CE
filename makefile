# ----------------------------
# Makefile Options
# ----------------------------

NAME         = CALCTOOL
COMPRESSED   = YES
ICON         = iconc.png
DESCRIPTION  = "CALC-TOOL-TI84-CE"

CFLAGS       = -Wall -Oz
CXXFLAGS     = -Wall -Oz

include $(shell cedev-config --makefile)
