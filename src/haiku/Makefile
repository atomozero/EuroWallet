## Haiku Generic Makefile v2.6 ##
# Copyright 2026, Andrea Bernardi.
# Copyright 2026, EuroWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
#
# Build on Haiku or RenkuOS:	make
# Translation catalogs:		make catkeys && make catalogs && make bindcatalogs

NAME = EuroWallet
TYPE = APP
APP_MIME_SIG = application/x-vnd.EuroWallet

CORE = ../core

SRCS = \
	App.cpp \
	MainWindow.cpp \
	OpenUriWindow.cpp \
	ResultForwarder.cpp \
	TosWindow.cpp \
	TransactionItem.cpp \
	$(CORE)/Amount.cpp \
	$(CORE)/JsonValue.cpp \
	$(CORE)/SocketTransport.cpp \
	$(CORE)/TalerUri.cpp \
	$(CORE)/WalletClient.cpp \
	$(CORE)/WalletModels.cpp \
	$(CORE)/WalletSocketCodec.cpp

RDEFS = EuroWallet.rdef

LIBS = be localestub network $(STDCPPLIBS)

LIBPATHS =

# Private headers of haiku_devel: AutoLocker.h (header-only, "shared") and
# AboutWindow.h ("interface").
SYSTEM_INCLUDE_PATHS = \
	$(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY private/interface) \
	$(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY private/shared)

LOCAL_INCLUDE_PATHS = $(CORE)

OPTIMIZE := FULL

# add "it" once locales/it.catkeys exists (make catkeys, then translate)
LOCALES = en

DEFINES =

WARNINGS = ALL

SYMBOLS :=

DEBUGGER :=

COMPILER_FLAGS =

LINKER_FLAGS =

APP_VERSION :=

DRIVER_PATH =

## Include the Makefile-Engine
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
