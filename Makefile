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

# Some scripts against my test data.

# "make cvtall" to extract and convert everything from the 6 Zen and Bandit files.
RES_INPUT:=bandit-exe bandit-graphics bandit-maps zen-exe zen-maps zen-sprites
cvtall:$(EXE); \
  rm -rf mid/data out/data && \
  mkdir mid/data out/data && \
  $(foreach F,$(RES_INPUT),$(EXE) convert -omid/data/$F test-data/$F.rsrc && ) \
  $(foreach F,$(RES_INPUT),$(EXE) convert -oout/data/$F mid/data/$F --dstfmt=modern && ) \
  $(EXE) applymasks out/data && \
  echo "All 6 Zen and Bandit files converted. See out/data"

# "make test" is transient; whatever I'm working on at the moment.
#test:$(EXE); \
#  rm -f out/data/testimg* && \
#  mkdir -p out/data && \
#  rm -rf mid/data/zen-exe && \
#  mkdir -p mid/data && \
#  $(EXE) convert -omid/data/zen-exe test-data/zen-exe.rsrc && \
#  $(EXE) convert -oout/data/testimg.wav mid/data/zen-exe/snd%20/133-bomb --dstfmt=modern && \
#  xdg-open out/data/testimg.wav
test:$(EXE);$(EXE) applymasks out/data
