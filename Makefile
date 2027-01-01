# GNU Make 4.3+；Windows 原生使用 mingw32-make 和 cmd.exe。
CC       ?= cc
AR       ?= ar
CFLAGS   ?= -O2 -Wall -Wextra
CPPFLAGS ?=
LDFLAGS  ?=
LDLIBS   ?=
ARFLAGS  := rcs

HEADERS := arena.h confc.h darray.h input.h rbtree.h markuplang.h qjson.h number.h passwd.h chttp.h
LIB_OBJ := build/obj/cds.o
WIN_DIR := build/windows
WIN_OBJ := $(WIN_DIR)/cds.o
WIN_A   := $(WIN_DIR)/libcds.a
WIN_DLL := $(WIN_DIR)/cds.dll
WIN_IMPLIB := $(WIN_DIR)/libcds.dll.a

DOXYGEN ?= doxygen
DOXYFILE := tools/docgen/Doxyfile
DOCGEN := tools/docgen/gen_docs.py
NOTES := tools/docgen/notes.toml
STAMP := docs/.docs.stamp
CHM := docs/CDS.chm

ifeq ($(OS),Windows_NT)
SHELL := cmd.exe
.SHELLFLAGS := /d /c
ifeq ($(origin CC),default)
CC := gcc
endif
WIN_CC ?= $(CC)
WIN_AR ?= $(AR)
PYTHON ?= python
CHMCMD ?= chmcmd
mkdir_p = if not exist "$(subst /,\,$@)" mkdir "$(subst /,\,$@)"
else
MINGW_PREFIX ?= x86_64-w64-mingw32-
WIN_CC ?= $(MINGW_PREFIX)gcc
WIN_AR ?= $(MINGW_PREFIX)ar
PYTHON ?= python3
CHMCMD ?= $(or $(shell command -v chmcmd),$(wildcard .t/chmtool/usr/bin/chmcmd),chmcmd)
mkdir_p = mkdir -p "$@"
endif

.PHONY: all libs static shared windows windows-static windows-shared docs html chm clean help

all: libs
libs: static shared

ifeq ($(OS),Windows_NT)
static: windows-static
shared: windows-shared
else
static: libcds.a
shared: libcds.so

$(LIB_OBJ): cds.c $(HEADERS) Makefile | build/obj
	$(CC) $(CPPFLAGS) -std=c99 -D_POSIX_C_SOURCE=200809L -pthread -fPIC -I. $(CFLAGS) -c $< -o $@

libcds.a: $(LIB_OBJ)
	$(AR) $(ARFLAGS) $@ $<

libcds.so: $(LIB_OBJ)
	$(CC) $(LDFLAGS) -pthread -shared -o $@ $< $(LDLIBS)
endif

windows: windows-static windows-shared
windows-static: $(WIN_A)
windows-shared: $(WIN_DLL) $(WIN_IMPLIB)

$(WIN_OBJ): cds.c $(HEADERS) Makefile | $(WIN_DIR)
	$(WIN_CC) $(CPPFLAGS) -std=c99 -I. $(CFLAGS) -c $< -o $@

$(WIN_A): $(WIN_OBJ)
	$(WIN_AR) $(ARFLAGS) $@ $<

# 一次链接同时生成 DLL 和导入库，任一缺失时都重新链接。
$(WIN_DLL) $(WIN_IMPLIB) &: $(WIN_OBJ)
	$(WIN_CC) $(LDFLAGS) -shared -Wl,--export-all-symbols,--out-implib,$(WIN_IMPLIB) -o $(WIN_DLL) $< -lbcrypt $(LDLIBS)

build/obj $(WIN_DIR): | build
build build/obj $(WIN_DIR):
	@$(mkdir_p)

docs chm: $(CHM)
html: $(STAMP)

$(STAMP): $(HEADERS) $(DOCGEN) $(NOTES) $(DOXYFILE) Makefile | build
	"$(DOXYGEN)" $(DOXYFILE)
	"$(PYTHON)" -X utf8 $(DOCGEN) --xml build/docgen/xml --out docs --notes $(NOTES) $(HEADERS)
	@"$(PYTHON)" -c "from pathlib import Path; Path('$@').touch()"

# 在切换到 docs 前解析编译器路径，支持相对路径和含空格的安装目录。
$(CHM): $(STAMP)
	"$(PYTHON)" -c "import os,shutil,subprocess,sys; tool=shutil.which(sys.argv[1]); tool or sys.exit('chmcmd not found: '+sys.argv[1]); subprocess.run([os.path.abspath(tool),'--no-html-scan','cds.hhp'],cwd='docs',check=True); sys.exit(0 if os.path.getsize('$@') else 1)" "$(CHMCMD)"

clean:
ifeq ($(OS),Windows_NT)
	@if exist build rmdir /s /q build
	@if exist docs rmdir /s /q docs
else
	rm -f libcds.a libcds.so
	rm -rf docs build
endif

help:
	@echo "libs / static / shared    Native libraries"
	@echo "windows / windows-static / windows-shared    MinGW-w64 libraries in build/windows"
	@echo "docs / html / chm    Generate documentation"
	@echo "clean    Remove libraries, build and docs"
