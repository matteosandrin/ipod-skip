# SPDX-License-Identifier: GPL-3.0-only
main_SOURCES := main.c
# sdk/ is the rvx-sdk of RepriseOS v0.5.1, see README.md. Not in git.
SDK ?= sdk
CROSS_COMPILE ?= arm-none-eabi-
# The SDK needs Python 3.11 or newer (tomllib). Use the first python3 that has it.
ifeq ($(origin PYTHON),undefined)
PYTHON := $(firstword $(foreach p,python3 python3.13 python3.12 python3.11,\
    $(if $(shell $(p) -c 'import tomllib' 2>/dev/null && echo y),$(p))) python3) -B
endif
include $(SDK)/rv.mk
