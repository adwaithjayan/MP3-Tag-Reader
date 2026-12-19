
CC = gcc

TARGET = mp3_tag

SRCS = main.c reader.c id3.c utils.c editor.c

HEADERS = common.h reader.h id3.h utils.h editor.h

all: $(TARGET)

$(TARGET): $(SRCS) $(HEADERS)
	$(CC) $(SRCS) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: all clean
