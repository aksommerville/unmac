Breaking down all the resource types that we find in Bandit.
So this will include standard types, and also ones I made up.

## MAP%20,DOOR,PATH,RdSp,RSpL,SCRT,SLST

Custom, in maps.
The maps and related data.
Most of these appear to have parallel IDs.

## SCRP

Custom, in maps.
Scripts! Readable text!
Good god, did I actually write a script engine for this?

## snd%20

Standard.
Raw PCM? We'll find out.

## PICT

High priority.
All three files have some.

## cicn

Color icon.
Definitely interesting.

## icl4,icl8,ics4,ics8,ICN%23,ics%23

Finder icons. At a glance, I think there's no header.

## icns

Just one, in bandit-graphics, with a crazy negative ID.
And it's huge: 23 kB.
Definitely uncompressed graphics, at a glance. Custom icon?

## PAT%20

Fill patterns.
8 bytes. So, just a bitmap, no header.
Lots of them in bandit-exe.

## ppat

I think this is a color pattern.
Just one, in bandit-exe.

## SPRT

Custom, in maps.
Sprite definition, clearly, but the format isn't obvious.

## TASK

Custom, in maps.
Some kind of tasks metadata. Doesn't make sense immediately.

## TEXT

In maps.
Unclear why some things would be TEXT and others STR.

## TMPL

Standardish. ResEdit templates for custom types.
I bet it's not hard to parse, and could help us make sense of the odd custom ones.

## DITL

Standard, "Dialogue Item List" if memory serves.

## DLOG

Standard, dialogue box.

## BNDL,FREF,Bndt

Related to Finder icons. Not interesting to us.

## CODE

The 68k executable. Wouldn't it be cool if we could do something with this?

## DATA

Just one, containing the string "Printer Dump" and some framing.
The hell is this?

## DREL

Just one and it's empty.

## LSP%10

Just one in the executable, and it's small.

## MSTR

One in each file, no idea what it's for.

## SIZE

Three in the executable.
Are these the memory recommendations?

## SORT

Just one, in the executable, two bytes.

## STR%23

String list. Executable and maps both have some.
2-byte count (meaningless), followed by Pascal strings.

## SVFL

Custom.
Save file.
But why do they exist in all three files?
(or at all? Saved games shouldn't live in the game data!)

## vers

Standard, in the executable.
Strings and version numbers for Get Info.

## WEPN

Custom.
Weapon definition. There's a dummy in the executable, and real ones in maps.

## ZERO

Standard.
4 bytes in the executable.
