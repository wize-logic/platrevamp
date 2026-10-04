CC     ?= gcc
FLEX   ?= flex
BISON  ?= bison

CFLAGS := -O2 -w -Iinclude -I.

GEN_SRCS := spec.tab.c tlcf.tab.c spec.yy.c tlcf.yy.c
GEN_HDRS := spec.tab.h tlcf.tab.h
SRCS     := container.c createlcf.c defval.c makelcf.c misc.c $(GEN_SRCS)
OBJS     := $(SRCS:%.c=%.o)

PROGRAM  := makelcf

.PHONY: all clean

all: $(PROGRAM)
	@:

clean:
	$(RM) $(PROGRAM) $(PROGRAM).exe $(OBJS) $(GEN_SRCS) $(GEN_HDRS)

$(PROGRAM): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

%.tab.c %.tab.h: %.y
	$(BISON) -d -p $*_yy -o $*.tab.c $<

%.yy.c: %.l
	$(FLEX) --nowarn -P$*_yy -o $@ $<

# The scanners include their parser's token numbers.
spec.yy.o: spec.tab.h
tlcf.yy.o: tlcf.tab.h
createlcf.o: tlcf.tab.h
makelcf.o: spec.tab.h
