# SPDX-License-Identifier: GPL-3.0-or-later
# XMBflac host tests: the pure modules (no PSP calls), built with the host
# compiler and sanitizers.
#
#   make -C tests          build and run

CC      ?= cc
BUILD   := ../build/tests
SRCDIR  := ../src

SRCS := test_main.c test_path.c test_flac_meta.c test_wav.c \
        $(SRCDIR)/path.c $(SRCDIR)/flac_meta.c $(SRCDIR)/wav.c

CFLAGS  := -std=gnu11 -O1 -g -Wall -Wextra -Werror -I$(SRCDIR) \
           -fsanitize=address,undefined -fno-sanitize-recover=all

.PHONY: all run clean

all: run

run: $(BUILD)/run_tests
	$<

$(BUILD)/run_tests: $(SRCS) $(wildcard *.h) $(wildcard $(SRCDIR)/*.h)
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(SRCS) -o $@

clean:
	rm -rf $(BUILD)
