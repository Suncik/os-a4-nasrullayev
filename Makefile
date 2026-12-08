CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11 -O2
TARGET  = fsutil
SRC     = main.c

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET)

test: $(TARGET)
	./$(TARGET) tree .
	./$(TARGET) du .
	./$(TARGET) find . main

clean:
	rm -f $(TARGET)

.PHONY: all test clean
