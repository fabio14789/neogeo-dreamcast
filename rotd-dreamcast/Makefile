# Rage of the Dragons no Dreamcast. Use o compilar.sh; na mao, com o KallistiOS ligado:  make ROM=rom
ROM ?= rom
# partes comuns do disco (tools/disco.py) e a pasta onde sai o GDI
DISCO ?= build/disco
SAIDA ?= gdi
FX = -O2 -fomit-frame-pointer -fno-strict-aliasing -Isrc
OBJ = $(addprefix build/,main_dc.o sound.o neo.o tiles.o m68k.o m68k_ops.o native.o)
all: build/1ST_READ.BIN build/ROD.DAT
	python3 tools/mkdisc.py build/1ST_READ.BIN build/ROD.DAT $(DISCO)/IP.BIN $(DISCO) $(SAIDA)
build/%.o: src/%.c src/neo.h src/m68k.h src/m68k_int.h src/sound.h src/vmulogo.h src/config.h src/cfgtela.h src/z80ops.h src/ymtab.h
	@mkdir -p build
	kos-cc $(FX) -c $< -o $@
build/%.o: gen/%.c src/m68k_int.h src/m68k.h
	@mkdir -p build
	kos-cc $(FX) -w -c $< -o $@
gen/m68k_ops.c: tools/gen68k.py
	@mkdir -p gen
	python3 tools/gen68k.py interp $@
gen/native.c: tools/gen68k.py gen/hist.txt gen/program.bin
	python3 tools/gen68k.py native gen/program.bin gen/hist.txt $@ 99.5
gen/program.bin:
	python3 -c "import sys;d=bytearray(open(sys.argv[1],'rb').read(0x100000));d[0::2],d[1::2]=d[1::2],d[0::2];open('gen/program.bin','wb').write(d)" "$(ROM)/p1.bin"
build/rod.elf: $(OBJ)
	kos-cc -o $@ $(OBJ)
build/1ST_READ.BIN: build/rod.elf
	sh-elf-objcopy -R .stack -O binary $< $@
build/ROD.DAT: tools/mkdata.py
	python3 tools/mkdata.py "$(ROM)" $@
clean:
	rm -rf build
