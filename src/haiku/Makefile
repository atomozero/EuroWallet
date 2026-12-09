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
	BankTransferWindow.cpp \
	ConfirmWindow.cpp \
	ConnectionView.cpp \
	DepositWindow.cpp \
	DetailsView.cpp \
	ExchangesWindow.cpp \
	Formatting.cpp \
	MainWindow.cpp \
	OpenUriWindow.cpp \
	QrCodeView.cpp \
	ResultForwarder.cpp \
	SendWindow.cpp \
	ShareLinkWindow.cpp \
	TextClipboard.cpp \
	TosWindow.cpp \
	TransactionColumns.cpp \
	TransactionWindow.cpp \
	WalletService.cpp \
	WithdrawWindow.cpp \
	WrappedText.cpp \
	$(CORE)/Amount.cpp \
	$(CORE)/JsonValue.cpp \
	$(CORE)/MarkdownText.cpp \
	$(CORE)/Payto.cpp \
	$(CORE)/SocketTransport.cpp \
	$(CORE)/TalerUri.cpp \
	$(CORE)/WalletClient.cpp \
	$(CORE)/WalletModels.cpp \
	$(CORE)/WalletSocketCodec.cpp \
	../thirdparty/qrcodegen/qrcodegen.cpp

RDEFS = EuroWallet.rdef Icon.rdef

LIBS = be columnlistview localestub network tracker $(STDCPPLIBS)

LIBPATHS =

# Private headers of haiku_devel: AutoLocker.h (header-only, "shared"),
# AboutWindow.h and ColumnListView.h ("interface", the latter linked from
# the static libcolumnlistview.a).
SYSTEM_INCLUDE_PATHS = \
	$(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY private/interface) \
	$(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY private/shared)

LOCAL_INCLUDE_PATHS = $(CORE) ../thirdparty/qrcodegen

OPTIMIZE := FULL

# locales/en.catkeys comes from "make catkeys"; translate it into
# locales/<language>.catkeys keeping its fingerprint, then
# "make bindcatalogs" embeds the catalogs in the executable.
LOCALES = en it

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
