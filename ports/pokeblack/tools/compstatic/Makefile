CC := gcc
CFLAGS := -O3

# blzone.c is a second program: it #includes compress.c and has its own main.
SRCS = $(filter-out blzone.c,$(wildcard *.c))
OBJS = $(SRCS:%.c=%.o)

prog := compstatic
extra := blzone

.PHONY: all clean

DEPDIR := .deps
DEPFLAGS = -MT $@ -MMD -MP -MF $(DEPDIR)/$*.d

all: $(prog) $(extra)
	@:

clean:
	$(RM) -r $(DEPDIR) $(OBJS) $(prog) $(prog).exe $(extra) $(extra).exe

$(prog): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

$(extra): blzone.c $(filter-out main.o compress.o,$(OBJS))
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^

$(OBJS): %.o: %.c
$(OBJS): %.o: %.c $(DEPDIR)/%.d | $(DEPDIR)
	$(CC) $(CFLAGS) $(DEPFLAGS) -c -o $@ $<

$(DEPDIR): ; @mkdir -p $@

DEPFILES := $(SRCS:%.c=$(DEPDIR)/%.d)
$(DEPFILES):

include $(wildcard $(DEPFILES))
