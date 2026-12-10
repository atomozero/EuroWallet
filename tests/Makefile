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
	$(CORE)/Payto.cpp \
	$(CORE)/TalerUri.cpp \
	$(CORE)/WalletClient.cpp $(CORE)/WalletModels.cpp \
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

clean:
	rm -rf $(OBJDIR)

.PHONY: all test sockettest clean
