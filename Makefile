
CC = gcc
CFLAGS = -Wall -Wextra -Werror -Iinclude

TARGET = ocsh

SRC = src/main.c \
      src/parser.c \
      src/executor.c \
      src/builtins.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all clean

