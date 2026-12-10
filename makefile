CC      = gcc
CFLAGS  = -Wall -Wextra -std=c11
TARGET  = mow
OBJ     = main.o helper.o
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
