# Apple clang 17.0.0 / ARM64 / macOS
# Note: does not warn on tautological unsigned compare in some cases

CC      = clang
CFLAGS  = -std=c99 -Wall -Wextra -Wpedantic -Werror \
          -Wtautological-compare \
          -fsanitize=address,undefined \
          -fno-omit-frame-pointer \
          -g

TARGET  = main
SRC     = main.c

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) -o $@ $^

clean:
	rm -f $(TARGET)
