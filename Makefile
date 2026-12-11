CC      ?= cc
CFLAGS  ?=	 -Wall -Wextra -O2 
TARGET  := build/myps
SRC     := src/myps.c

all: $(TARGET)

$(TARGET): $(SRC)
	@mkdir -p build
	$(CC) $(CFLAGS) -o $@ $<

test: $(TARGET)
	@bash tests/run_tests.sh

clean:
	rm -rf build

.PHONY: all test clean