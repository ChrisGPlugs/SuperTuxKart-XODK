# SuperTuxKart 0.6.2a for the original Xbox, built with XODK.
# make: build/xbox/default.xbe; make iso: build/SuperTuxKart.iso. See PORT_NOTES.md.

XODK_WS ?= $(abspath $(CURDIR)/../..)
XODK_SDK ?= $(XODK_WS)/sdk/current/xodk

XODK_TITLE := SuperTuxKart
XODK_TITLE_ID := 53544B06
XODK_EXCEPTIONS := yes
# 720p and 720x480 are offered on 128 MB consoles only (PORT_NOTES.md, 720p): the XBE must not ask for the 64 MB limit.
XODK_MEMORY_128MB := yes

STK := supertuxkart-0.6.2a-src/src
PLIB := third_party/plib

# The game: the sources upstream's src/Makefile.am builds (ENet is not built; see PORT_NOTES.md), and the port's own.
STK_SOURCES := $(shell sed -n '/^supertuxkart_SOURCES/,/^$$/p;/^libstatic_ssg_a_SOURCES/,/^$$/p' $(STK)/Makefile.am \
    | tr -d '\\' | tr -s ' \t' '\n' | grep -E '\.cpp$$' | sed 's|^|$(STK)/|')
STK_SOURCES += $(wildcard $(STK)/xbox/*.cpp)
# OpenAL and libvorbis are not on the Xbox: these two are replaced by src/xbox/ (PORT_NOTES.md, audio).
STK_SOURCES := $(filter-out $(STK)/audio/sfx_openal.cpp $(STK)/audio/music_ogg.cpp,$(STK_SOURCES))

# Bullet 2.68 as bundled: everything under bullet/src (its Makefile.am lists the same 91 files).
BULLET_SOURCES := $(shell find $(STK)/bullet/src -name '*.cpp' | sort)

# PLIB: only the libraries STK uses. fntBitmap.cxx (bitmap fonts, unused by STK) is left out: it needs glBitmap, which
# XODK does not have.
PLIB_SOURCES := $(wildcard $(PLIB)/src/util/*.cxx $(PLIB)/src/sg/*.cxx $(PLIB)/src/ssg/*.cxx) $(PLIB)/src/fnt/fnt.cxx $(PLIB)/src/fnt/fntTXF.cxx \
    $(PLIB)/src/ssgAux/ssgaShapes.cxx $(PLIB)/src/ssgAux/ssgaPatch.cxx $(PLIB)/src/ssgAux/ssgaTeapot.cxx

XODK_SOURCES := $(STK_SOURCES) $(BULLET_SOURCES) $(PLIB_SOURCES)

PORT_DEFINES := -DVERSION=\"0.6.2a\" -DPACKAGE=\"supertuxkart\" -DBT_NO_PROFILE
# A test build: make STK_ARGS="-N --track jungle --numkarts 4" builds those arguments in (an Xbox title has no command
# line), e.g. to start a race at boot. Commas also separate them (STK_ARGS=-N,--track,jungle, for xodk-run.sh's
# --make-args). They go in build/generated/stk_args.h, rewritten only when they change.
STK_ARGS ?=
stk_comma := ,
XODK_CXXFLAGS_EXTRA := $(PORT_DEFINES) -I$(CURDIR)/build/generated -I$(CURDIR)/$(STK)/xbox/compat -I$(CURDIR)/$(STK)/xbox/enet_offline -I$(CURDIR)/$(STK) -I$(CURDIR)/$(STK)/bullet/src \
    -I$(CURDIR)/$(PLIB) -I$(CURDIR)/$(PLIB)/plib

include $(XODK_SDK)/xodk.mk

# PLIB's sources end in .cxx, which rules.mk has no rule for: the same rule as its .cpp one.
$(BUILD)/objects/%.cxx.o: $(SOURCE_ROOT)/%.cxx $(XODK)/make/toolchain.mk
	@mkdir -p $(@D)
	@echo "[ CXX  ] $*.cxx"
	$(QUIET)$(CXX) $(XODK_CXXFLAGS) $(EXTRA_FLAGS) $(EXTRA_CXXFLAGS) -MD -MP -c -o $@ $<

# The game's data on the disc: D:\data. tools/stage_data.py mirrors upstream's data/ into build/stage/data, leaving out
# what the Xbox build never reads, and build/xbox/data links to it (make iso copies it into the image).
STAGE_DATA := $(OUTPUT)/stage/data
.PHONY: stage-data
stage-data:
	@python3 -I tools/stage_data.py supertuxkart-0.6.2a-src/data $(STAGE_DATA)
	@mkdir -p $(XBOX_DIR) && ln -sfn $(STAGE_DATA) $(XBOX_DIR)/data
all: stage-data
$(ISO): stage-data


STK_ARGS_HEADER := $(CURDIR)/build/generated/stk_args.h
.PHONY: stk-args-header
stk-args-header:
	@mkdir -p $(dir $(STK_ARGS_HEADER))
	@printf '%s\n' $(if $(strip $(STK_ARGS)),'#define XODK_STK_ARGS "$(subst $(stk_comma), ,$(subst ",,$(STK_ARGS)))"','/* no built-in arguments */') > $(STK_ARGS_HEADER).new
	@cmp -s $(STK_ARGS_HEADER).new $(STK_ARGS_HEADER) && rm $(STK_ARGS_HEADER).new || mv $(STK_ARGS_HEADER).new $(STK_ARGS_HEADER)
# Every source that includes the header waits for it: alloc_trace.cpp compiled against the previous build's header
# under -j, which put its 2 MB table in some test builds and not others.
$(BUILD)/objects/$(STK)/main.cpp.o $(BUILD)/objects/$(STK)/xbox/alloc_trace.cpp.o: stk-args-header

# The build stamp (YYMMDD.NNN HASH[+], tools/build_stamp.py) in build/generated/build_stamp.h: shown at the main menu's
# bottom right and printed at boot. The day's number is kept in .build_counter (git-ignored).
BUILD_STAMP_HEADER := $(CURDIR)/build/generated/build_stamp.h
.PHONY: build-stamp
build-stamp:
	@python3 -I tools/build_stamp.py $(BUILD_STAMP_HEADER) $(CURDIR)/.build_counter "$(STK_ARGS)"
# A normal (not order-only) prerequisite: the sources are compiled again at every make, as the dependency files do not
# make them follow the generated header (the menu showed an older build's stamp, 2026-12-09); main.cpp is anyway.
$(BUILD)/objects/$(STK)/main.cpp.o $(BUILD)/objects/$(STK)/gui/main_menu.cpp.o: build-stamp
