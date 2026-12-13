# sudo apt install bison flex
# make        builds ./calcplus
# make check  runs the sample programs

CC      := gcc
CFLAGS  := -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Isrc
BISON   := bison
FLEX    := flex
# -Werror=conflicts-* makes the build fail if the grammar has a conflict.
BISONFLAGS := -d -v -Werror=conflicts-sr -Werror=conflicts-rr

BIN := calcplus
SRCS := src/parser.tab.c src/lex.yy.c src/ast.c src/errors.c tests/parse_driver.c

.PHONY: all check clean

all: $(BIN)

$(BIN): $(SRCS) src/ast.h src/errors.h src/parser.tab.h
	$(CC) $(CFLAGS) -o $@ $(SRCS)

src/parser.tab.c src/parser.tab.h src/parser.output &: src/parser.y src/ast.h
	$(BISON) $(BISONFLAGS) -o src/parser.tab.c src/parser.y

src/lex.yy.c: src/scanner.l src/parser.tab.h
	$(FLEX) -o $@ src/scanner.l

check: $(BIN)
	@fail=0; \
	for f in tests/valid/*.calc; do \
	  if ./$(BIN) "$$f"; then echo "ok $$f"; else echo "FAIL $$f"; fail=1; fi; \
	done; \
	for f in tests/invalid/*.calc; do \
	  if ./$(BIN) "$$f" > /tmp/calcplus.err 2>&1; then \
	    echo "FAIL $$f (was accepted)"; fail=1; \
	  elif ! grep -q "syntax error: line " /tmp/calcplus.err; then \
	    echo "FAIL $$f (no line number)"; cat /tmp/calcplus.err; fail=1; \
	  else echo "ok $$f"; fi; \
	done; \
	exit $$fail

clean:
	rm -f $(BIN) src/parser.tab.c src/parser.tab.h src/parser.output src/lex.yy.c
