# --- patch.init / common.mk ---

# Allow overriding library paths via environment variables or command-line args.
# Defaults to the existing relative location if unset.
LIBDAISY_DIR ?= ../../../DaisyExamples/libDaisy
DAISYSP_DIR  ?= ../../../DaisyExamples/DaisySP

# Default source list: the target's .cpp file + the shared util.cpp
CPP_SOURCES ?= $(TARGET).cpp ../util/util.cpp

# Include the core libDaisy build rules
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

# Logging enabled by default; disable with: make LOG=0
LOG ?= 1

ifeq ($(LOG), 1)
  CPPFLAGS_LOG = -DLOG_ON
endif

# Common compilation flags (must be placed after include $(SYSTEM_FILES_DIR)/Makefile
# so that libDaisy's 'CPPFLAGS = $(CFLAGS)' assignment is not suppressed by GNU Make's override)
override CPPFLAGS += -I../util $(CPPFLAGS_LOG)
override CFLAGS   += -Werror -Wno-error=attributes

# Ensure programming targets rebuild the application before flashing
program-dfu: all
program: all
