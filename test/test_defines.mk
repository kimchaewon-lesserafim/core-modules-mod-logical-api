MACHINE = $(shell $(CC) -dumpmachine)

SRCDIR = $(realpath ../../src)
LAN_SRCDIR = $(realpath ../../src/lan)
SUBNET_SRCDIR = $(realpath ../../src/subnet)
WAN_SRCDIR = $(realpath ../../src/wan)
OBJDIR = $(realpath ../../output/$(MACHINE)/coverage)
INCDIR = $(realpath ../../include ../../include_priv ../include ../common)
COMMON_SRCDIR = $(realpath ../common/)

HEADERS = $(wildcard $(INCDIR)/*.h)
SOURCES = $(wildcard $(SRCDIR)/*.c)
SOURCES += $(wildcard $(LAN_SRCDIR)/*.c)
SOURCES += $(wildcard $(SUBNET_SRCDIR)/*.c)
SOURCES += $(wildcard $(WAN_SRCDIR)/*.c)
SOURCES += $(wildcard $(COMMON_SRCDIR)/*.c)

CFLAGS += -Werror -Wall -Wextra -Wno-attributes\
		  --std=gnu99 -fPIC -g3 -Wmissing-declarations \
		  $(addprefix -I ,$(INCDIR)) -I$(OBJDIR)/.. \
		  -fkeep-inline-functions -fkeep-static-functions \
		   -Wno-format-nonliteral \
		  $(shell pkg-config --cflags cmocka) -pthread -DUNIT_TEST

LDFLAGS += -fkeep-inline-functions -fkeep-static-functions \
		   $(shell pkg-config --libs cmocka) \
		   -lamxc -lamxj -lamxm -lamxo -lamxp -lamxd \
		   -lamxb -lsahtrace -lipat -lnetmodel -ldhcpoptions -lamxut
