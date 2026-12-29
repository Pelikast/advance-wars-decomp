# Advance Wars (USA) - matching decompilation
# "make" builds advancewars.gba and checks that it is identical to the original.

ROM  := advancewars.gba
ELF  := build/advancewars.elf
SHA1 := d0a0a4cfe9b95ac7118f7ef476f014ca0242eb65

# binutils: from the system if present, otherwise from devkitARM
DEVKITARM ?= /opt/devkitpro/devkitARM
PREFIX    ?= $(shell command -v arm-none-eabi-ld >/dev/null 2>&1 && echo arm-none-eabi- || echo $(DEVKITARM)/bin/arm-none-eabi-)

AGBCC_DIR ?= tools/agbcc
AGBCC     := $(AGBCC_DIR)/bin/agbcc
OLD_AGBCC := $(AGBCC_DIR)/bin/old_agbcc

CPP     := $(PREFIX)cpp
AS      := $(PREFIX)as
LD      := $(PREFIX)ld
OBJCOPY := $(PREFIX)objcopy
PYTHON  ?= python3

# default options, changed for a few files by build/flags.mk
CC1       := $(OLD_AGBCC)
INTERWORK := -mthumb-interwork
OPT       := -O2

.PHONY: all compare clean
.DELETE_ON_ERROR:
.SECONDARY:

all: compare

compare: $(ROM)
	@echo "$(SHA1)  $(ROM)" | sha1sum -c -

$(ROM): $(ELF)
	$(OBJCOPY) -O binary $< $@

-include build/flags.mk

build/flags.mk: config/functions.csv config/symbols.csv tools/layout.py
	@$(PYTHON) tools/layout.py
	@touch $@

build/layout.ld build/asm.s build/data.s: build/flags.mk ;

$(ELF): $(OBJS) build/asm.o build/data.o build/layout.ld
	$(LD) -T build/layout.ld -Map build/advancewars.map -o $@

build/asm.o build/data.o: build/%.o: build/%.s baserom.gba
	$(AS) -mcpu=arm7tdmi -o $@ $<

build/src/%.o: src/%.c $(wildcard include/*.h)
	@mkdir -p $(@D)
	@echo "CC $<"
	@$(CPP) -P -nostdinc -undef -I include $< build/src/$*.i
	@$(CC1) $(INTERWORK) $(OPT) -fhex-asm -w build/src/$*.i -o build/src/$*.s
	@printf '\n\t.text\n\t.align 2, 0\n' >> build/src/$*.s
	@$(AS) -mcpu=arm7tdmi -o $@ build/src/$*.s
	@rm -f build/src/$*.i build/src/$*.s

baserom.gba:
	$(error Put your own copy of the game here, named baserom.gba (Advance Wars, USA))

clean:
	rm -rf build $(ROM)
