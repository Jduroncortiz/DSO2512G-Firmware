# Shared toolchain selection. Every tool is independently overridable on the make command line or environment.
#   TOOLCHAIN=gcc   (default, reference: xPack GNU Arm Embedded GCC 14.2.1-1.1)   TOOLCHAIN=clang  (Clang + LLD)
#   XPACK_DIR=<dir>  location of the xPack install (GCC binutils are also used by the clang preset only if you do not override them)
#   TC=<prefix->     full prefix for GNU tools (e.g. /opt/x/bin/arm-none-eabi-)
#   CC= LD= OBJCOPY= OBJDUMP= SIZE= NM=   explicit tools, each independent of the others
# Examples:
#   make TOOLCHAIN=clang                                  (clang, ld.lld, llvm-objcopy/objdump/size/nm from PATH)
#   make TOOLCHAIN=clang LD=ld.lld-17 OBJCOPY=llvm-objcopy-17
#   make CC=arm-none-eabi-gcc LD=arm-none-eabi-ld        (GNU compiler with an explicit linker)
TOOLCHAIN ?= gcc
XPACK_DIR ?= $(HOME)/armtc/xpack-arm-none-eabi-gcc-14.2.1-1.1
ifeq ($(origin TC),undefined)
  ifneq ($(wildcard $(XPACK_DIR)/bin/arm-none-eabi-gcc $(XPACK_DIR)/bin/arm-none-eabi-gcc.exe),)
    TC := $(XPACK_DIR)/bin/arm-none-eabi-
  else
    TC := arm-none-eabi-
  endif
endif
ifeq ($(TOOLCHAIN),clang)
  CC      ?= clang --target=arm-none-eabi
  LD      ?= ld.lld
  OBJCOPY ?= llvm-objcopy
  OBJDUMP ?= llvm-objdump
  SIZE    ?= llvm-size
  NM      ?= llvm-nm
  LDEXTRA ?=
else
  CC      ?= $(TC)gcc
  LD      ?= $(TC)ld
  OBJCOPY ?= $(TC)objcopy
  OBJDUMP ?= $(TC)objdump
  SIZE    ?= $(TC)size
  NM      ?= $(TC)nm
  LDEXTRA ?= --no-warn-rwx-segments
endif
# make's built-in CC default must not shadow the selection above
ifeq ($(origin CC),default)
  CC := $(if $(filter clang,$(TOOLCHAIN)),clang --target=arm-none-eabi,$(TC)gcc)
endif
ifeq ($(origin LD),default)
  LD := $(if $(filter clang,$(TOOLCHAIN)),ld.lld,$(TC)ld)
endif
# linking is always done by the linker itself (no compiler driver): same arguments for GNU ld and LLD
LDCOMMON := -nostdlib --gc-sections $(LDEXTRA)
check-toolchain:
	@echo "CC=$(CC)"; echo "LD=$(LD)"; echo "OBJCOPY=$(OBJCOPY)"; $(CC) --version | head -1; $(LD) --version | head -1
	@$(CC) --version | grep -q '14\.2\.1' || echo 'NOTE: compiler is not the reference xPack GCC 14.2.1-1.1 (outputs/hashes may differ)'
