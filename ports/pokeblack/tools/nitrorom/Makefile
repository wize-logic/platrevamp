CC ?= gcc

CFLAGS := -std=gnu17 -O3 -Wall -Wextra -Wno-unused-result -Wno-stringop-overflow -Iinclude
LDLIBS := $(shell pkg-config --libs libpng)
CFLAGS += $(shell pkg-config --cflags libpng)

SRCS := \
	src/libs/clip.c \
	src/libs/config.c \
	src/libs/fileio.c \
	src/libs/sheets.c \
	src/libs/strings.c \
	src/nitrorom.c \
	src/nitrorom_list.c \
	src/nitrorom_pack.c \
	src/packer.c \
	src/parse/cfg_arm.c \
	src/parse/cfg_banner.c \
	src/parse/cfg_header.c \
	src/parse/cfg_rom.c \
	src/parse/csv_addfile.c

OBJS := $(SRCS:%.c=%.o)

PROGRAM := nitrorom

.PHONY: all clean

all: $(PROGRAM)
	@:

clean:
	$(RM) $(PROGRAM) $(PROGRAM).exe $(OBJS)

$(PROGRAM): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)
