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
  echo "All 6 Zen and Bandit files converted. See out/data"

# "make test" is transient; whatever I'm working on at the moment.
# This iteration requires mid/data first, so "make cvtall" once in advance.
#test:$(EXE);rm -f out/data/bandit-exe-icl4-128* && $(EXE) convert -oout/data/bandit-exe-icl4-128 mid/data/bandit-exe/icl4/128 && xdg-open out/data/bandit-exe-icl4-128.png
#test:$(EXE);$(EXE) describe test-data/bandit-exe.rsrc

# zen-exe:PICT:131 ("Clovis Sommerville presents") has a nonzero offset. ...fixed
# zen-sprites:PICT:2058 (cat) got a ridiculous stride. ...fixed
# mid/data/bandit-graphics/PICT/1273-old_hippo_mask:  pixmap_copybits_rle16 ...fixed
# zen-exe:cicn:128: 1-bit color plane
# zen-exe:cicn:129: non-full mask
# mid/data/bandit-exe/cicn/137: Unexpected EOF. <-- plus about 10 more like it.
# zen-exe:cicn:130: Decodes fine, but all transparent. ...actually correct. For (130,131,132,133). These must have a modified mask at runtime or something.
test:$(EXE); \
  rm -f out/data/testimg* && \
  mkdir -p out/data && \
  rm -rf mid/data/zen-exe && \
  mkdir -p mid/data && \
  $(EXE) convert -omid/data/zen-exe test-data/zen-exe.rsrc && \
  $(EXE) convert -oout/data/testimg.wav mid/data/zen-exe/snd%20/133-bomb --dstfmt=modern && \
  xdg-open out/data/testimg.wav
