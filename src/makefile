SUPPORTED_PLATFORMS = tg5040 tg5050
DEFAULT_PLATFORM = tg5040

ifeq (,$(PLATFORM))
PLATFORM=$(UNION_PLATFORM)
endif

ifeq (,$(PLATFORM))
PLATFORM=$(DEFAULT_PLATFORM)
endif

ifeq (,$(filter $(PLATFORM),$(SUPPORTED_PLATFORMS)))
$(error Invalid PLATFORM '$(PLATFORM)'. Supported: $(SUPPORTED_PLATFORMS))
endif

ifeq (,$(CROSS_COMPILE))
$(error Missing CROSS_COMPILE for this toolchain)
endif

TARGET = fms-midi-sync
CC = $(CROSS_COMPILE)gcc
PRODUCT = ../bin/$(PLATFORM)/$(TARGET).elf

SOURCE = main.c config.c fileops.c
CFLAGS += -O2 -Wall -Wextra -std=gnu99
LDFLAGS += -lm

all:
	mkdir -p ../bin/$(PLATFORM)
	$(CC) $(SOURCE) -o $(PRODUCT) $(CFLAGS) $(LDFLAGS)

clean:
	rm -f ../bin/tg5040/$(TARGET).elf ../bin/tg5050/$(TARGET).elf
