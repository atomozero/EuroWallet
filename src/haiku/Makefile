## Haiku Generic Makefile v2.6 ##
# Copyright 2026, Andrea Bernardi.
# Copyright 2026, SkeiWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
#
# Build on Haiku or RenkuOS:	make
# Translation catalogs:		make catkeys && make catalogs && make bindcatalogs

NAME = SkeiWallet
TYPE = APP
APP_MIME_SIG = application/x-vnd.SkeiWallet

CORE = ../core

SRCS = \
	App.cpp \
	BankAccountsWindow.cpp \
	BankTransferWindow.cpp \
	ConfirmWindow.cpp \
	ConnectionView.cpp \
	DepositWindow.cpp \
	DetailsView.cpp \
	ExchangesWindow.cpp \
	Formatting.cpp \
	MainWindow.cpp \
	OpenUriWindow.cpp \
	PayTemplateWindow.cpp \
	QrCodeView.cpp \
	ResultForwarder.cpp \
	SendWindow.cpp \
	Settings.cpp \
	SettingsWindow.cpp \
	ShareLinkWindow.cpp \
	SpendingCharts.cpp \
	SpendingWindow.cpp \
	TextClipboard.cpp \
	TosWindow.cpp \
	TransactionColumns.cpp \
	TransactionWindow.cpp \
	WalletService.cpp \
	WithdrawAmountWindow.cpp \
	WithdrawWindow.cpp \
	WrappedText.cpp \
	$(CORE)/Amount.cpp \
	$(CORE)/HistoryCsv.cpp \
	$(CORE)/JsonValue.cpp \
	$(CORE)/MarkdownText.cpp \
	$(CORE)/Notifications.cpp \
	$(CORE)/Payto.cpp \
	$(CORE)/Spending.cpp \
	$(CORE)/SocketTransport.cpp \
	$(CORE)/TalerUri.cpp \
	$(CORE)/WalletClient.cpp \
	$(CORE)/WalletFiles.cpp \
	$(CORE)/WalletModels.cpp \
	$(CORE)/WalletSocketCodec.cpp \
	../thirdparty/qrcodegen/qrcodegen.cpp

# Built-in wallet-core: "make QTART=<quickjs-tart source tree>", with
# libtalerwalletcore.so built in its build/ directory. Without it SkeiWallet
# uses the wallet service (taler-wallet-cli on Node.js). libtalerwalletcore
# is AGPL-3.0-or-later: a binary linked with it is distributed under the
# AGPL; it is looked up in lib/ next to the executable.
QTART ?=
ifneq ($(QTART),)
	SRCS += $(CORE)/EmbeddedTransport.cpp
endif

RDEFS = SkeiWallet.rdef Icon.rdef ButtonIcons.rdef

LIBS = be columnlistview localestub network tracker $(STDCPPLIBS)

LIBPATHS =
ifneq ($(QTART),)
	LIBS += talerwalletcore
	LIBPATHS += $(QTART)/build
endif

# Private headers of haiku_devel: AutoLocker.h (header-only, "shared"),
# AboutWindow.h and ColumnListView.h ("interface", the latter linked from
# the static libcolumnlistview.a).
SYSTEM_INCLUDE_PATHS = \
	$(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY private/interface) \
	$(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY private/shared)

LOCAL_INCLUDE_PATHS = $(CORE) ../thirdparty/qrcodegen
ifneq ($(QTART),)
	LOCAL_INCLUDE_PATHS += $(QTART)
endif

OPTIMIZE := FULL

# locales/en.catkeys comes from "make catkeys"; translate it into
# locales/<language>.catkeys keeping its fingerprint, then
# "make bindcatalogs" embeds the catalogs in the executable.
LOCALES = en it

DEFINES =
ifneq ($(QTART),)
	DEFINES += EW_WITH_EMBEDDED
endif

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
