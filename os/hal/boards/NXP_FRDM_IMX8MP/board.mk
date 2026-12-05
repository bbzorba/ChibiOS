# List of all the board related files.
BOARDSRC = $(CHIBIOS)/os/hal/boards/NXP_FRDM_IMX8MP/board.c

# Required include directories
BOARDINC = $(CHIBIOS)/os/hal/boards/NXP_FRDM_IMX8MP

# Shared variables
ALLCSRC += $(BOARDSRC)
ALLINC  += $(BOARDINC)
