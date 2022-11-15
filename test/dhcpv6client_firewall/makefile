include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

WRAP_FUNC=-Wl,--wrap=
MOCK_WRAP=amxc_var_new \
          amxb_call \
		  netmodel_openQuery_getFirstParameter \
          netmodel_openQuery_getAddrs \
          netmodel_cleanup \
          netmodel_initialize \
          netmodel_closeQuery

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))

include ../test_targets.mk
