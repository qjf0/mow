CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11
TARGET  = mow
SRC     = main.c helper.c $(wildcard modes/*.c)
OBJ     = $(SRC:.c=.o)
HDR     = mow.h config.h

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c $(HDR)
	$(CC) $(CFLAGS) -c $< -o $@

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET) $(OBJ)

.PHONY: all run clean
