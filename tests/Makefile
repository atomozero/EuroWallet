# Copyright 2026, Andrea Bernardi.
# Copyright 2026, SkeiWallet contributors. All rights reserved.
# Distributed under the terms of the MIT License.
#
# Builds and runs the tests of the portable core. Works on Haiku, RenkuOS
# and other POSIX systems (g++ or clang++).
#
#	make				build the tests
#	make test			run the unit tests
#	make sockettest		run SocketTest against tests/fake_wallet_server.py
#	make demotest QTART=<quickjs-tart tree>
#						run the built-in wallet-core against the public
#						GNU Taler demo (needs internet, a few minutes)

CXX ?= g++
CXXFLAGS ?= -std=c++11 -O1 -g -Wall -Wextra -Werror
OBJDIR := objects
CORE := ../src/core
SOCKET ?= $(or $(TMPDIR),/tmp)/skeiwallet-test-$(shell id -u).sock

ifeq ($(shell uname -s),Haiku)
	LIBS := -lnetwork
else
	LIBS := -lpthread
endif

CORE_SOURCES := $(CORE)/Amount.cpp $(CORE)/JsonValue.cpp $(CORE)/MarkdownText.cpp \
	$(CORE)/Payto.cpp $(CORE)/Spending.cpp \
	$(CORE)/TalerUri.cpp \
	$(CORE)/WalletClient.cpp $(CORE)/WalletModels.cpp \
	$(CORE)/HistoryCsv.cpp $(CORE)/Notifications.cpp \
	$(CORE)/WalletFiles.cpp \
	$(CORE)/WalletSocketCodec.cpp $(CORE)/SocketTransport.cpp
CORE_OBJECTS := $(patsubst $(CORE)/%.cpp,$(OBJDIR)/%.o,$(CORE_SOURCES))

all: $(OBJDIR)/CoreTest $(OBJDIR)/SocketTest

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(OBJDIR)/%.o: $(CORE)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -I$(CORE) -MMD -MP -c $< -o $@

$(OBJDIR)/%.o: %.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -I$(CORE) -MMD -MP -c $< -o $@

$(OBJDIR)/CoreTest: $(OBJDIR)/CoreTest.o $(CORE_OBJECTS)
	$(CXX) $^ -o $@ $(LIBS)

$(OBJDIR)/SocketTest: $(OBJDIR)/SocketTest.o $(CORE_OBJECTS)
	$(CXX) $^ -o $@ $(LIBS)

# rebuild what includes a changed header
-include $(wildcard $(OBJDIR)/*.d)

test: $(OBJDIR)/CoreTest
	./$(OBJDIR)/CoreTest

sockettest: $(OBJDIR)/SocketTest
	rm -f $(SOCKET); python3 fake_wallet_server.py $(SOCKET) & server=$$!; \
	for i in 1 2 3 4 5 6 7 8 9 10; do [ -S $(SOCKET) ] && break; sleep 0.2; done; \
	./$(OBJDIR)/SocketTest $(SOCKET); status=$$?; \
	kill $$server; wait $$server 2>/dev/null; exit $$status

# libtalerwalletcore is AGPL and not part of this repository
QTART ?=
QTART_BUILD ?= $(QTART)/build
DEMO_DATABASE ?= $(or $(TMPDIR),/tmp)/skeiwallet-demotest-$(shell id -u).sqlite3

$(OBJDIR)/embedded/%.o: $(CORE)/%.cpp | $(OBJDIR)
	mkdir -p $(OBJDIR)/embedded
	$(CXX) $(CXXFLAGS) -DEW_WITH_EMBEDDED -I$(CORE) -I$(QTART) -MMD -MP \
		-c $< -o $@

$(OBJDIR)/embedded/EmbeddedDriver.o: EmbeddedDriver.cpp | $(OBJDIR)
	mkdir -p $(OBJDIR)/embedded
	$(CXX) $(CXXFLAGS) -DEW_WITH_EMBEDDED -I$(CORE) -I$(QTART) -MMD -MP \
		-c $< -o $@

$(OBJDIR)/EmbeddedDriver: $(OBJDIR)/embedded/EmbeddedDriver.o \
		$(patsubst $(OBJDIR)/%,$(OBJDIR)/embedded/%,$(CORE_OBJECTS)) \
		$(OBJDIR)/embedded/EmbeddedTransport.o
	$(CXX) $^ -o $@ -L$(QTART_BUILD) -ltalerwalletcore \
		-Wl,-rpath,$(abspath $(QTART_BUILD)) $(LIBS)

-include $(wildcard $(OBJDIR)/embedded/*.d)

demotest:
	@[ -n "$(QTART)" ] || { echo "usage: make demotest QTART=<quickjs-tart tree>"; exit 2; }
	$(MAKE) $(OBJDIR)/EmbeddedDriver
	rm -f $(DEMO_DATABASE)*
	python3 demo_test.py ./$(OBJDIR)/EmbeddedDriver $(DEMO_DATABASE)

clean:
	rm -rf $(OBJDIR)

.PHONY: all test sockettest demotest clean
