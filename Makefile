CC      = /opt/amiga/bin/m68k-amigaos-gcc
AS      = /opt/amiga/bin/vasmm68k_mot
CFLAGS  = -noixemul -U__libnix__ -D__OSCOMPAT -m68000 -O1 -s -Wall -Wextra -I.
ASFLAGS = -Fhunk -m68000 -DOSCOMPAT=1 -quiet
LDFLAGS = -noixemul -m68000 -s

TARGET  = AcillDemo2
OBJS    = main.o demo_assets.o scroll_data.o mod_data.o ptplayer.o

GEN_SRCS = demo_assets.c demo_assets.h scroll_data.c scroll_data.h mod_data.c mod_data.h

.PHONY: all clean assets

all: $(TARGET)
	python3 ~/Amiga/Projects/make_icon.py $(TARGET) 16384

assets: $(GEN_SRCS)

$(GEN_SRCS): build_assets.py logo.png scrolltext.txt funky.mod
	python3 build_assets.py

main.o: main.c demo_assets.h scroll_data.h mod_data.h ptplayer.h SDI_compiler.h
	$(CC) $(CFLAGS) -c main.c -o main.o

demo_assets.o: demo_assets.c demo_assets.h
	$(CC) $(CFLAGS) -c demo_assets.c -o demo_assets.o

scroll_data.o: scroll_data.c scroll_data.h
	$(CC) $(CFLAGS) -c scroll_data.c -o scroll_data.o

mod_data.o: mod_data.c mod_data.h
	$(CC) $(CFLAGS) -c mod_data.c -o mod_data.o

ptplayer.o: ptplayer.asm
	$(AS) $(ASFLAGS) -o ptplayer.o ptplayer.asm

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $(TARGET)

clean:
	rm -f $(OBJS) $(TARGET) $(TARGET).info $(GEN_SRCS)
