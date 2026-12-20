# Unmac

2026-03-20

Trying to find my old 68k and PowerPC Mac games.
I'll need to decode BinHex, CompactPro, StuffIt, and possibly HFS.
This repo will manage all those files thru one simple CLI.

Putting the core conversions under `src/mac/`.
Everything in there is privileged to define its own API, whatever makes sense for the format.
Will try to keep `src/mac/` as portable as possible.
But they generally will require sr_encoder from `serial.h`.

Those all tie together to an API using our `struct file`, managed by `unmac_dispatch.c` and `main.c`.

Using unmac is a simple command: `unmac -oOUTPUT INPUT`.
The conversions we perform are driven by dotted suffixes of both paths.

Mac files with their three forks (I count Finder Info as a fork) produce up to three files:
 - BASENAME
 - BASENAME.rsrc
 - BASENAME.finfo

Archives (including disk images) must unpack into a directory, which must not exist initially.

UPDATE 2026-12-18.
Dusting this thing off because I really do want map and graphics sizes for Bandit and Master Zen.
I think we can leave off HFS, StuffIt, and CompactPro. hfsutils and unar take care of those for us.
But we do need unpacking resource files, and I want to convert individual resources too, especially PICT.
As I recall, PICT contains drawing commands kind of like SVG or PDF. We'll only be concerned with bitmap commands.

## TODO

If StuffIt starts looking too painful, there is `unar`, which seems to work for them.
And `resource_dasm` for resource forks (and so much more!) tho I haven't gotten it working yet.

- [x] !!! Something is badly broken, probably CompactPro. The Master Zen songs I decoded there are wrong. `unar` decodes them correctly.

- [x] compactpro decode
- - [x] Multiple blocks.
- - [x] Failing lots of self-references. I suspect we're supposed to do the RLE on the fly.
- - [x] finfo

- [ ] binhex encode
- [x] compactpro decode
- [ ] compactpro encode
- [ ] stuffit decode
- [ ] stuffit encode
- [x] macbinary decode
- [x] macbinary encode
- [ ] hfs decode
- [ ] hfs encode

- [ ] I'm beginning to dislike the automatic "unpack" behavior. Better to explicitly say what kind of conversion I expect...
- [ ] At a high level, sanitize file names before creating files.
- [x] Helper to pack and unpack resource forks.
- [x] Converting PICT? Maybe only if they're composed only of CopyBits commands.
- [x] The other image types should be a snap: ICON, cicn...
- [ ] Would be really cool to extract assets from HyperCard stacks. That might be too much.
- [ ] Read-only mode, omit '-o' and have it describe the input (by content, not path). eg "This is a BinHex file, it should be named '.hqx'" or "This is a StuffIt file, and here's its TOC:"
- [ ] Finish PICT conversion. Three packing cases are unimplemented because I don't have test images.
- [ ] PICT: We're not handling mismatched bounds correctly. Visible in a few bandit-exe images, where we get some excess on the right shoulder.
- [ ] cicn: These are probably the same as PICT CopyBits commands, ie PixMap.
- [x] Lots of PICT errors from Zen, eg: unpacked/zen-sprites/PICT/141:ERROR: 2186/4362 Unknown PICT opcode 0xe400. ...we need the >250 rule for regular packed too.
- [ ] unpacked/zen-maps/PICT/522:ERROR: PICT file contains multiple pixmaps. We require exactly one.
- - bounds: 0,0,98,423 (t,l,b,r)
- - bounds: 98,0,196,423 (t,l,b,r)
- - PICT 522 is one of the dialogue pics, should be roughly 312x168.
- - OK the pattern seems clear. Whatever I used to encode these decided to segment large images into multiple pixmaps.
- - [ ] I guess we do need to allow multiple pixmaps.
- - - We're not going to do transfer modes and everything, but even just the simplest blitting is going to be tricky.
- - - I guess it makes sense to expand everything to RGBX as we decode.
- [x] Also there's tons of graphics in the Zen executable, not just the two resource files.

- [x] 20060613-games: All StuffIt, and lots of promising archives. ...ha ha wow, a bunch I didn't even remember
- [x] ANDYGAMES05/Release12_25_05.sit.hqx
- [x] ANDYGAMES05/tetris.sit.hqx
- [x] giant-backup/archive/20071103: books11 ie2 dice minesweeper, and others duplicated elsewhere ...actually we already had Minesweeper and I don't care about the others.
