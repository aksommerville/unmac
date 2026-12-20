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
cvtall:$(EXE); \
  rm -rf mid/data out/data && \
  mkdir mid/data out/data && \
  $(EXE) unpack -omid/data/bandit-exe test-data/bandit-exe.rsrc && \
  $(EXE) unpack -omid/data/bandit-graphics test-data/bandit-graphics.rsrc && \
  $(EXE) unpack -omid/data/bandit-maps test-data/bandit-maps.rsrc && \
  $(EXE) unpack -omid/data/zen-exe test-data/zen-exe.rsrc && \
  $(EXE) unpack -omid/data/zen-maps test-data/zen-maps.rsrc && \
  $(EXE) unpack -omid/data/zen-sprites test-data/zen-sprites.rsrc && \
  $(EXE) convert -oout/data/bandit-exe mid/data/bandit-exe && \
  $(EXE) convert -oout/data/bandit-graphics mid/data/bandit-graphics && \
  $(EXE) convert -oout/data/bandit-maps mid/data/bandit-maps && \
  $(EXE) convert -oout/data/zen-exe mid/data/zen-exe && \
  $(EXE) convert -oout/data/zen-maps mid/data/zen-maps && \
  $(EXE) convert -oout/data/zen-sprites mid/data/zen-sprites && \
  echo "All 6 Zen and Bandit files converted. See out/data"

# "make test" is transient; whatever I'm working on at the moment.
# This iteration requires mid/data first, so "make cvtall" once in advance.
#test:$(EXE);rm -f out/data/bandit-exe-icl4-128* && $(EXE) convert -oout/data/bandit-exe-icl4-128 mid/data/bandit-exe/icl4/128 && xdg-open out/data/bandit-exe-icl4-128.png
test:$(EXE);$(EXE) describe test-data/bandit-exe.rsrc
