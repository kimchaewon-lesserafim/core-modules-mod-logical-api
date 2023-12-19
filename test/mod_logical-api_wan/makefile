include ../test_defines.mk

TARGET = run_test
TARGET_MODULE =
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

LDFLAGS += -g

include ../test_targets.mk
