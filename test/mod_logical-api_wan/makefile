include ../test_defines.mk

TARGET = run_test
TARGET_MODULE = ../modules_under_test/mod-logical-api.so
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

WRAP_FUNC=-Wl,--wrap=
MOCK_WRAP = netmodel_getParameters \
			netmodel_getFirstParameter \
			netmodel_getAddrs \
			netmodel_getFirstIPv6Prefix \
			netmodel_getIntfs \
			netmodel_hasFlag \
			amxb_be_who_has \


LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))

include ../test_targets.mk
