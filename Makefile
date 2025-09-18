TOOLCHAIN_PATH=C:\WinAVR-20100110\bin
# TOOLCHAIN_PATH=E:\Programm\Arduino\hardware\tools\avr\bin
CC=$(TOOLCHAIN_PATH)\avr-g++.exe
SIZE=$(TOOLCHAIN_PATH)\avr-size.exe
DUDE=$(TOOLCHAIN_PATH)\avrdude.exe
# DUDE=D:\Users\Roma\AppData\Local\Arduino15\packages\arduino\tools\avrdude\6.3.0-arduino17/bin/avrdude.exe
OBJ_COPY=$(TOOLCHAIN_PATH)\avr-objcopy.exe
OBJ_DUMP=$(TOOLCHAIN_PATH)\avr-objdump.exe
AR=$(TOOLCHAIN_PATH)\avr-ar.exe
# SOURCE=main.cpp state_machine.cpp states.cpp driver_controller.cpp sleep.cpp timer.cpp ac_detector.cpp pins.cpp power_controller.cpp button.cpp
SOURCE=$(wildcard *.c)
# OBJ=$(SOURCE:.cpp=.o)
OBJ=$(patsubst %.cpp,%.o,$(SOURCE))
LIB=$(SOURCE:.cpp=.h)
OUT=main.out
OUT_HEX=main.ino.hex
MMCU=atmega328p
CFLAGS=-Os -std=c++11 -Wall --param=min-pagesize=0 -I include/
LDFLAGS=-I include/
# DUDE_CONFIG=E:\Programm\Arduino\hardware\tools\avr\etc\avrdude.conf
DUDE_CONFIG=$(TOOLCHAIN_PATH)\avrdude.conf
# DUDE_CONFIG=D:\Users\Roma\AppData\Local\Arduino15\packages\arduino\tools\avrdude\6.3.0-arduino17\etc\avrdude.conf
DUDE_PART_ID=m328p
DUDE_PORT=COM3
DUDE_PROGRAMMER=stk500v1


all: build size

put: build to_raw flush

build: $(OBJ)
	$(CC) -mmcu=$(MMCU) $(CFLAGS) -o $(OUT) $(OBJ)

%.o: %.cpp
	$(CC) -mmcu=$(MMCU) $(CFLAGS) -o $@ -c $<


size:
	$(SIZE) -B --total --common $(OBJ)
	$(SIZE) -B --total --common $(OUT)

to_raw:
	$(OBJ_COPY) -O ihex $(OUT) $(OUT_HEX)

to_assembly:
	$(CC) -mmcu=$(MMCU) $(CFLAGS) -S -fverbose-asm $(SOURCE)

dump:
	$(OBJ_DUMP) -d -S $(OUT)
	
flush:
	$(DUDE) -C$(DUDE_CONFIG) -p$(DUDE_PART_ID) -P$(DUDE_PORT) -c$(DUDE_PROGRAMMER) -Uflash:w:$(OUT_HEX) -b19200 -v

clean:
	@del *.o *.s *.out *.hex *.a

archive:
	$(AR) -r "lib.a" $(OBJ) 
