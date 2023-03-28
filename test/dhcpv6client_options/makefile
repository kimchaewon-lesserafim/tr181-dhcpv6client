include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

WRAP_FUNC=-Wl,--wrap=
MOCK_WRAP=amxm_so_open \
          amxm_execute_function \
		  netmodel_openQuery_getFirstParameter \
          netmodel_openQuery_getAddrs \
          netmodel_cleanup \
          netmodel_initialize \
          netmodel_closeQuery \
          amxp_timer_new \
          amxp_timer_delete \
          amxp_timer_start

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))

include ../test_targets.mk
