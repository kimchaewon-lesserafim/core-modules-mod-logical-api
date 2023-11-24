include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

WRAP_FUNC=-Wl,--wrap=netmodel_getParameters,--wrap=netmodel_getFirstParameter,--wrap=netmodel_getAddrs,--wrap=netmodel_getFirstIPv6Prefix,--wrap=amxb_be_who_has

LDFLAGS += -g $(WRAP_FUNC)

include ../test_targets.mk
