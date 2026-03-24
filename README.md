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

## TODO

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

- [ ] At a high level, sanitize file names before creating files.
- [ ] Helper to pack and unpack resource forks.
- [ ] Converting PICT? Maybe only if they're composed only of CopyBits commands.
- [ ] The other image types should be a snap: ICON, cicn...
- [ ] Would be really cool to extract assets from HyperCard stacks. That might be too much.

