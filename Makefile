all:
.SILENT:
.SECONDARY:
PRECMD=echo "  $@" ; mkdir -p $(@D) ;

CC:=gcc -c -MMD -O3 -Isrc -Werror -Wimplicit
LD:=gcc
LDPOST:=-lz

CFILES:=$(shell find src -name '*.c')
OFILES:=$(patsubst src/%.c,mid/%.o,$(CFILES))
-include $(OFILES:.o=.d)
mid/%.o:src/%.c;$(PRECMD) $(CC) -o$@ $<

EXE:=out/unmac
all:$(EXE)
$(EXE):$(OFILES);$(PRECMD) $(LD) -o$@ $^ $(LDPOST)

clean:;rm -rf mid out tmp

#test:$(EXE);rm -rf tmp* ; $(EXE) -otmp test-data/Bandit.cpt.hqx
#test:$(EXE);rm -rf tmp* ; $(EXE) -otmp "test-data/Release 12_25_05.hqx"
#test:$(EXE);rm -rf tmp* ; $(EXE) -otmp "test-data/multi.cpt.hqx"
#test:$(EXE);rm -rf tmp* ; $(EXE) -otmp "test-data/tetris.sit.hqx"
test:$(EXE);rm -rf tmp* ; $(EXE) -otmp test-data/zen.cpt.hqx
#test:$(EXE);$(EXE)
