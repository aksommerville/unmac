# Unmac

2026-03-20

Trying to find my old 68k and PowerPC Mac games.
I'll need to decode BinHex, CompactPro, StuffIt, and possibly HFS.
This repo will manage all those files thru one simple CLI.

Putting the core conversions under `src/mac/`.
Everything in there is privileged to define its own API, whatever makes sense for the format.
Will try to keep `src/mac/` as portable as possible.
But they generally will require sr_encoder from `serial.h`.

2026-12-22

Originally intended to support HFS, StuffIt, and CompactPro, but those are too complicated.
And unnecessary: Use `hfsutils` for HFS, and `unar` for StuffIt and CompactPro.

Using unmac:
 - `unmac describe FILE`: One-line description.
 - `unmac list FILE`: Detailed listing of resources or MacBinary/BinHex innards.
 - `unmac convert -oOUTPUT INPUT [--dstfmt=FORMAT]`: Unpack or convert one file.
 - - `--dstfmt=modern` to get PNG or WAV from PICT or snd.
 - - BinHex and MacBinary produce a directory by default. `--dstfmt=data` or `--dstfmt=res` or `--dstfmt=finfo` to pull just one inner file.
 - - Resource forks produce a directory, containing type directories, which contain each resource as one regular file.
 - - Resource IDs emit unsigned (so I'm not leading file names with a dash).
 - - Resource names, every byte that isn't a letter, digit, or underscore is URL-encoded.
 - `unmac applymasks DIRECTORY`: Rewrite PNG files in place, for PICT resources with adjacent IDs, where the higher ID is a mask for the lower.

Supported formats:
 - BinHex: read/write
 - MacBinary: read/write
 - Resource forks: Read only
 - PICT: Bitmap commands convert to PNG. Vector commands are discarded. Some bitmap cases are missing because I didn't have text data.
 - cicn, icl8, etc: Can convert to PNG.
 - snd: Can convert to WAV if it's a single uncompressed sample command.

## TODO

- [ ] Would be really cool to extract assets from HyperCard stacks. That might be too much.
- [ ] Finish PICT conversion. Three packing cases are unimplemented because I don't have test images.
- [ ] MACE3 and MACE6 snd compression. We have some files using MACE3. Haven't found any detailed description of the algorithm, and I'm not up to blindly guessing it.
