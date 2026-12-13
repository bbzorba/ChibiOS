# Required platform files.
PLATFORMSRC := $(CHIBIOS)/os/hal/ports/common/ARMCMx/nvic.c \
               $(CHIBIOS)/os/hal/ports/IMX8M/MIMX8MP/hal_lld.c

# Required include directories.
PLATFORMINC := $(CHIBIOS)/os/hal/ports/common/ARMCMx \
               $(CHIBIOS)/os/hal/ports/IMX8M/MIMX8MP

# Optional platform files.
ifeq ($(USE_SMART_BUILD),yes)

# Configuration files directory
ifeq ($(HALCONFDIR),)
  ifeq ($(CONFDIR),)
    HALCONFDIR = .
  else
    HALCONFDIR := $(CONFDIR)
  endif
endif

HALCONF := $(strip $(shell cat $(HALCONFDIR)/halconf.h | egrep -e "\#define"))

else
endif

# Drivers compatible with the platform.
include $(CHIBIOS)/os/hal/ports/IMX8M/LLD/ECSPIv1/driver.mk
include $(CHIBIOS)/os/hal/ports/IMX8M/LLD/GPIOv1/driver.mk
include $(CHIBIOS)/os/hal/ports/IMX8M/LLD/GPTv1/driver.mk
include $(CHIBIOS)/os/hal/ports/IMX8M/LLD/I2Cv1/driver.mk
include $(CHIBIOS)/os/hal/ports/IMX8M/LLD/RPMSGv1/driver.mk
include $(CHIBIOS)/os/hal/ports/IMX8M/LLD/UARTv1/driver.mk

# Shared variables
ALLCSRC += $(PLATFORMSRC)
ALLINC  += $(PLATFORMINC)
