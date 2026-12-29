#-------------------------------------------------------------------------------
# The Wii U-side installer of fakemote's Wii U Pro Controller cIOS (see README.md)
#
#   make D2X_DIR=<a d2x cIOS installer folder set up for fakemote> MODULE_VERSION=v79
#
# Needs devkitPPC, wut, mbedtls (the wiiu portlib) and libmocha. LIBMOCHA: where libmocha is, if it isn't
# installed under $(DEVKITPRO)/wut/usr.
#-------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitpro")
endif

TOPDIR ?= $(CURDIR)

APP_NAME	:= Install ProMote
APP_SHORTNAME	:= Install ProMote
APP_AUTHOR	:= fakemote-wiiupro

include $(DEVKITPRO)/wut/share/wut_rules

TARGET		:=	procontroller_cios
BUILD		:=	build
SOURCES		:=	src src/wad_tools
INCLUDES	:=	include src

# The d2x modules, FAKEMOTE.app and their map, built into the program
D2X_DIR		?=	d2x
MODULE_VERSION	?=	unknown
SLOT		?=	253

CFLAGS	:=	$(MACHDEP) $(INCLUDE) -O2 -pipe -Wall -Wextra \
			-D__WIIU__ -D__WUT__ -Wno-trigraphs \
			-DCIOS_SLOT=$(SLOT) -DMODULE_VERSION=\"$(MODULE_VERSION)\"
CXXFLAGS	:=	-std=gnu++20 $(CFLAGS)
ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-g $(ARCH) $(RPXSPECS) -Wl,-Map,$(notdir $*.map)
LIBS	:=	-lmocha -lmbedcrypto -lwut -lm
LIBDIRS	:=	$(PORTLIBS) $(WUT_ROOT) $(WUT_ROOT)/usr $(LIBMOCHA)

#-------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#-------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(sort $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp))) embedded.cpp)

export LD	:=	$(CXX)
export OFILES	:=	$(CPPFILES:.cpp=.o) $(CFILES:.c=.o)
export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) -I$(CURDIR)/$(BUILD)
export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

ifneq (,$(wildcard $(TOPDIR)/icon.png))
	export APP_ICON := $(TOPDIR)/icon.png
endif

.PHONY: $(BUILD) clean all embedded

all: $(BUILD)

# (Written afresh each time: the module is what changes between builds)
embedded:
	@python3 -I gen_embedded.py "$(D2X_DIR)" src/embedded.cpp

$(BUILD): embedded
	@mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -fr $(BUILD) $(TARGET).wuhb $(TARGET).rpx $(TARGET).elf $(TARGET)_stripped.elf src/embedded.cpp

#-------------------------------------------------------------------------------
else
.PHONY:	all

DEPENDS	:=	$(OFILES:.o=.d)

all	:	$(OUTPUT).wuhb

$(OUTPUT).wuhb	:	$(OUTPUT).rpx
$(OUTPUT).rpx	:	$(OUTPUT).elf
	@powerpc-eabi-objcopy -R .note.GNU-stack $(OUTPUT).elf $(OUTPUT)_stripped.elf
	@elf2rpl $(OUTPUT)_stripped.elf $(OUTPUT).rpx
$(OUTPUT).elf	:	$(OFILES)

-include $(DEPENDS)

#-------------------------------------------------------------------------------
endif
#-------------------------------------------------------------------------------
