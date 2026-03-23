#include "unmac.h"

const char *exename="unmac";

/* XXX Hammer CompactPro's LZSS compression, figure it out.
 */
#include "mac/compactpro.h"

/*
master zen and the churning sea of blood

listmastd tmaster zen and theaster zeeste maste1: titlemastermast (bass+piano). maybe replace?
2masomaseandr zenr zen a and 1
guitar solmastomaster zeninal
3: death (doomaster zen and the masCtr zsteyesterlfmasiaster zer zen and the ct/tempastxntaster zen and tn (royalaster ze thn probably
5: rterar zenaria. veryaster zm6: samiaga (villagter zenn aastste theter zen and the chmashodl/d bosster zen lmmast zeastr zc5"ter en aster zeoo zepster z) zenn and th ster zeoaen lotr zen aooandm master Cvstercidergromasterster ster zensteand tii xmaster ze master zen and 8teraeer ister zen ar zld zester ze
smoooer ster Per zen master zen amaster zeneast4astermasl1hter zen and thester zecr zoen emas above (triber zester zen and thrr zen acr zygnome forr zmaster zen and themaster zeamazzen vyitch shifr znaster zen (mastemaster zen aslwyste and ster zen ar zt sky beyondmaster zenaast:n amasukostemaszenter?r zen ater zen anlterimaster zentter zenvnr's zessterastster ster en ter zenf ter zen and asta1ter zeter zen and ot aster zenster ze9asta"e
1r zmasmastamaster steter zr zen and and thr zelste giption

 zen aamaster s quicktiter zen and fditer  zen and tl3 mast ter zen ter zen and the flattenr zluand oando zeil:masten and the churnastsatn and the churningteren and the churnin9sten.mov"master pvtmasgiumbermasb snsecutivemastdlimitastepn anmas)tclter zen and the chster zenr zer r zo r zmaster zent ltyterr zen abter 1pn atsterster z1oe n aer zr and the churni o?ter0ter zen and 
mastn and r zir zenlumzen lk en mas ?r2n amaster zenn and the zeiottermasmasmas


===== 

master zen and the churning sea of blood

list{4,0}{3,13}{18,0}{8,1}e{3,2} {5,0}1: title{6,0}{4,0} (bass+piano). maybe replace?
2{3,0}o{3,0}e{3,11}{5,5}{7,5}{5,10}1
guitar sol{4,0}o{10,0}inal
3: death (doom{18,1}{3,0}Ct{3,5}{3,2}ye{4,2}lf{3,0}i{8,1}{15,5}t/temp{3,1}xnt{15,1}n (royal{8,1}{3,14}n probably
5: r{3,3}

...and so on
*/

/*
00000000  3e 00 00 00 00 00 00 05  00 00 00 00 00 00 00 00  |>...............|
00000010  00 30 70 00 08 68 09 88  79 96 89 99 99 99 60 00  |.0p..h..y.....`.|
00000020  09 00 09 00 00 00 00 00  00 90 00 00 00 00 00 00  |................|
00000030  00 04 65 54 66 64 97 45  54 68 55 46 67 85 70 0a  |..eTfd.EThUFg.p.|
00000040  00 01 34 53 55 50 60 05  00 60 08 23 33 63 45 54  |..4SUP`..`.#3cET|
00000050  66 07 70 ce 5b 5e 7a c7  c4 f4 89 69 94 5f b4 e3  |f.p.[^z....i._..|
00000060  1e de 35 d2 9a 75 8d a7  28 b7 48 e7 5b 5b 2c 30  |..5..u..(.H.[[,0|
00000070  ad 36 ba 07 e7 e3 6a 63  86 1c 79 45 e9 7a cd a1  |.6....jc..yE.z..|
00000080  08 e1 ce 5b 6d f9 77 a4  b4 b7 cf d6 33 96 fc e7  |...[m.w.....3...|
00000090  1a cf bd 65 8c ff cc 3e  c1 60 99 f3 2a d6 7b c7  |...e...>.`..*.{.|
000000a0  0e be 29 79 6b 1b 5a a8  59 d2 9a 4a b8 7e bc a3  |..)yk.Z.Y..J.~..|
000000b0  29 ca fd a3 86 56 b6 6f  d0 7f b7 28 f7 9a 3a f4  |)....V.o...(..:.|
000000c0  0a 36 9e b7 fc ef 3c fb  8b f1 a5 de 5a 47 0d 6d  |.6....<.....ZG.m|
000000d0  bc aa da 3f e9 1d f5 b7  39 73 ae f8 7e fc a3 52  |...?....9s..~..R|
000000e0  49 2e 92 d6 92 f5 8f 33  d7 75 59 ff 1c a3 69 67  |I......3.uY...ig|
000000f0  49 75 94 70 f3 4a d6 5d  56 1a 21 a7 f7 f0 3b 5b  |Iu.p.J.]V.!...;[|
00000100  2a fe 79 47 3b 6d b3 72  b9 85 cc 11 71 fd fd 12  |*.yG;m.r....q...|
00000110  1d 6d 5a c6 77 19 7e 69  8d ec 2b b4 8e d6 d7 5b  |.mZ.w.~i..+....[|
00000120  6b 1f 67 0a 7f be 51 e3  4c a7 af 5d 6c 04 47 0d  |k.g...Q.L..]l.G.|
00000130  b1 a7 d7 a5 23 f0 e1 0f  1f d1 25 33 ca 3a cb 5c  |....#.....%3.:.\|
00000140  8c 57 86 d9 da d6 3c 63  ff 97 c7 c3 a4 c5 fb 31  |.W....<c.......1|
00000150  05 78 f6 7a 2b c4 b6 3b  30 89 73 b7 99 c7 0b eb  |.x.z+..;0.s.....|
00000160  4e 6c f1 e7 aa dc 4b bf  5d 2d 9c e3 a5 b5 2b f1  |Nl....K.]-....+.|
00000170  c2 59 cb e1 39 e7 7a 5f  1e d1 b7 6a 74 2e 8e ae  |.Y..9.z_...jt...|
00000180  0c 1f 1b 57 df 71 b3 d7  59 6f 1b 7b 6f 1c e7 bd  |...W.q..Yo.{o...|
00000190  b4 c9 d2 42 e4 68 78 f6  b0 c0 e1 3f c5 ae ca 92  |...B.hx....?....|
000001a0  8e 97 59 e7 4d 7e 5b 19  b2 31 23 86 33 ab 3a 43  |..Y.M~[..1#.3.:C|
000001b0  e8 29 71 6a 3e 96 bc 38  95 ff 62 97 a4 f0 e2 50  |.)qj>..8..b....P|
000001c0  42 4a 0d 91 ca be 96 75  1c 75 a7 7b d2 da 61 83  |BJ.....u.u.{..a.|
000001d0  59 25 36 8f bf 8a 63 ed  7a 11 cc e9 95 12 43 9c  |Y%6...c.z.....C.|
000001e0  af eb 08 43 71 e9 1d 2b  2b de 7a 16 be 13 eb 1f  |...Cq..++.z.....|
000001f0  58 ca 57 92 13 7b 45 b4  ae ff 48 ff bf d8 f4 f5  |X.W..{E...H.....|
00000200  ce de 7d 14 ef e6 e1 d6  9e 33 e7 3d 43 9c 6d a6  |..}......3.=C.m.|
00000210  d3 c7 c5 e9 e6 68 65 5a  67 4b a2 ee 9a 1f 3b e3  |.....heZgK....;.|
00000220  52 3d 8d b2 9e 16 d0 57  4b c5 6f b9 16 f3 49 c7  |R=.....WK.o...I.|
00000230  b9 b7 46 32 f1 b4 e0 d9  97 57 bd 8b 7f 84 fd 1f  |..F2.....W......|
00000240  4c 10 6b 4b 46 5a f8 cc  e4 57 da 0e 84 7f 9a fd  |L.kKFZ...W......|
00000250  8d 50 e3 9a 65 2d 72 00  00                       |.P..e-r..|
*/

/* september 05 -- errors during decode:
00000000  00 00 01 22 00 00 01 22  32 00 00 00 00 00 00 00  |..."..."2.......|
00000010  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000020  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000030  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000040  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000050  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000060  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000070  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000080  00 00 00 00 00 00 00 00  00 00 00 00 00 73 1e 00  |.............s..|
00000090  c0 00 0d 00 00 00 34 00  44 00 00 00 03 00 04 00  |......4.D.......|
000000a0  06 00 02 00 0f eb 90 00  00 00 08 00 00 00 00 00  |................|
000000b0  00 00 00 00 00 00 00 00  00 53 4f 52 54 03 5e 00  |.........SORT.^.|
000000c0  80 00 1c 00 00 00 00 7a  73 47 6d 00 00 00 0a 1c  |.......zsGm.....|
000000d0  bf ff ff 00 00 00 04 04  f2 0d 2c                 |..........,|
000000db
*/
/* september 05 -- encoded:
80 # literals table
25 65 40 60 50 60 05 06 00 00 00 00 00 00 50 50 
00 60 00 00 00 00 60 00 00 60 60 00 00 00 00 00 
00 00 60 06 00 00 00 05 00 66 60 00 00 00 00 60 
00 00 00 00 00 00 06 00 00 05 00 00 00 60 00 00 
55 60 00 00 00 00 00 00 60 00 00 00 00 00 00 00 
00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 06 
60 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 
00 00 00 00 00 06 00 00 00 60 00 00 00 00 00 05 
08 # lengths table
00 01 20 00 00 00 00 20 
01 # offsets table
10 
# begin data stream
92 a4 13 70 15 
04 e1 33 f5 90 13 1b e7 d9 68 73 8c e4 06 ae 52 6b 9a a6 df de c3 b6 36 7d 70 e9 da be f3 29 70 fe 79 c7 9f 80 b6 cb be 69 a0 b2 94 ff 6e f0 00 00

1 00 = 0x00
1 00 = 0x00
1 01010 = 0x01
0 10 0 000100 = (4,0,4) <-- invalid source range
1 101110 = 0x22
0 0 0 000101 = (3,0,5) <-- invalid source range
01
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
144/194: Self-reference 3 @ -5 (dstc=4)
cpt self-reference, invalid source range 3@-1/4, around 144:0x02/194
matched code 0x00000002 length 2 = 0x00000004
matched code 0x00000000 length 1 = 0x00000000
146/194: Self-reference 4 @ -4 (dstc=4)
matched code 0x00000030 length 6 = 0x00000032
146/194: Literal 0x32
matched code 0x00000000 length 2 = 0x00000000
147/194: Literal 0x00
matched code 0x00000013 length 5 = 0x00000081
148/194: Literal 0x81
matched code 0x0000003a length 6 = 0x00000082
148/194: Literal 0x82
matched code 0x00000012 length 5 = 0x00000080
149/194: Literal 0x80
**** rle 128 of 0x00 ****
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
150/194: Self-reference 3 @ -4 (dstc=138)
matched code 0x00000011 length 5 = 0x00000073
151/194: Literal 0x73
matched code 0x0000000f length 5 = 0x0000001e
152/194: Literal 0x1e
matched code 0x00000000 length 2 = 0x00000000
152/194: Literal 0x00
matched code 0x0000003d length 6 = 0x000000c0
153/194: Literal 0xc0
matched code 0x00000000 length 2 = 0x00000000
153/194: Literal 0x00
matched code 0x0000000d length 5 = 0x0000000d
154/194: Literal 0x0d
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
155/194: Self-reference 3 @ -28 (dstc=147)
matched code 0x00000031 length 6 = 0x00000034
156/194: Literal 0x34
matched code 0x00000000 length 2 = 0x00000000
157/194: Literal 0x00
matched code 0x00000032 length 6 = 0x00000044
157/194: Literal 0x44
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
159/194: Self-reference 3 @ -6 (dstc=153)
matched code 0x0000000b length 5 = 0x00000003
159/194: Literal 0x03
matched code 0x00000000 length 2 = 0x00000000
160/194: Literal 0x00
matched code 0x00000004 length 4 = 0x00000004
160/194: Literal 0x04
matched code 0x00000000 length 2 = 0x00000000
161/194: Literal 0x00
matched code 0x0000002b length 6 = 0x00000006
162/194: Literal 0x06
matched code 0x00000000 length 2 = 0x00000000
162/194: Literal 0x00
matched code 0x0000002a length 6 = 0x00000002
163/194: Literal 0x02
matched code 0x00000000 length 2 = 0x00000000
163/194: Literal 0x00
matched code 0x0000002d length 6 = 0x0000000f
164/194: Literal 0x0f
matched code 0x0000003e length 6 = 0x000000eb
165/194: Literal 0xeb
matched code 0x0000003b length 6 = 0x00000090
166/194: Literal 0x90
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
167/194: Self-reference 3 @ -29 (dstc=167)
matched code 0x0000000c length 5 = 0x00000008
168/194: Literal 0x08
matched code 0x00000003 length 2 = 0x0000000e
matched code 0x00000000 length 1 = 0x00000000
169/194: Self-reference 14 @ -51 (dstc=171)
matched code 0x00000035 length 6 = 0x00000053
170/194: Literal 0x53
matched code 0x00000010 length 5 = 0x0000004f
171/194: Literal 0x4f
matched code 0x00000034 length 6 = 0x00000052
171/194: Literal 0x52
matched code 0x00000036 length 6 = 0x00000054
172/194: Literal 0x54
matched code 0x0000000b length 5 = 0x00000003
173/194: Literal 0x03
matched code 0x00000037 length 6 = 0x0000005e
174/194: Literal 0x5e
matched code 0x00000000 length 2 = 0x00000000
174/194: Literal 0x00
matched code 0x00000012 length 5 = 0x00000080
175/194: Literal 0x80
matched code 0x00000000 length 2 = 0x00000000
175/194: Literal 0x00
matched code 0x0000000e length 5 = 0x0000001c
176/194: Literal 0x1c
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
177/194: Self-reference 3 @ -63 (dstc=195)
matched code 0x00000000 length 2 = 0x00000000
178/194: Literal 0x00
matched code 0x00000039 length 6 = 0x0000007a
179/194: Literal 0x7a
matched code 0x00000011 length 5 = 0x00000073
179/194: Literal 0x73
matched code 0x00000033 length 6 = 0x00000047
180/194: Literal 0x47
matched code 0x00000038 length 6 = 0x0000006d
181/194: Literal 0x6d
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
182/194: Self-reference 3 @ -22 (dstc=203)
matched code 0x0000002c length 6 = 0x0000000a
183/194: Literal 0x0a
matched code 0x0000000e length 5 = 0x0000001c
184/194: Literal 0x1c
matched code 0x0000003c length 6 = 0x000000bf
185/194: Literal 0xbf
matched code 0x00000014 length 5 = 0x000000ff
185/194: Literal 0xff
matched code 0x00000014 length 5 = 0x000000ff
186/194: Literal 0xff
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
187/194: Self-reference 3 @ -44 (dstc=211)
matched code 0x00000004 length 4 = 0x00000004
188/194: Literal 0x04
matched code 0x00000004 length 4 = 0x00000004
189/194: Literal 0x04
matched code 0x0000003f length 6 = 0x000000f2
189/194: Literal 0xf2
matched code 0x0000000d length 5 = 0x0000000d
190/194: Literal 0x0d
matched code 0x0000002f length 6 = 0x0000002c
191/194: Literal 0x2c
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
192/194: Self-reference 3 @ -0 (dstc=219)
cpt self-reference, invalid source range 3@219/219, around 192:0x04/194
matched code 0x00000000 length 1 = 0x00000003
matched code 0x00000000 length 1 = 0x00000000
193/194: Self-reference 3 @ -0 (dstc=219)
cpt self-reference, invalid source range 3@219/219, around 193:0x02/194
cpt failed to read self-reference around 194:0x01/194

00000000  80 25 65 40 60 50 60 05  06 00 00 00 00 00 00 50  |.%e@`P`........P|
00000010  50 00 60 00 00 00 00 60  00 00 60 60 00 00 00 00  |P.`....`..``....|
00000020  00 00 00 60 06 00 00 00  05 00 66 60 00 00 00 00  |...`......f`....|
00000030  60 00 00 00 00 00 00 06  00 00 05 00 00 00 60 00  |`.............`.|
00000040  00 55 60 00 00 00 00 00  00 60 00 00 00 00 00 00  |.U`......`......|
00000050  00 00 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |................|
00000060  06 60 00 00 00 00 00 00  00 00 00 00 00 00 00 00  |.`..............|
00000070  00 00 00 00 00 00 06 00  00 00 60 00 00 00 00 00  |..........`.....|
00000080  05 08 00 01 20 00 00 00  00 20 01 10 92 a4 13 70  |.... .... .....p|
00000090  15 04 e1 33 f5 90 13 1b  e7 d9 68 73 8c e4 06 ae  |...3......hs....|
000000a0  52 6b 9a a6 df de c3 b6  36 7d 70 e9 da be f3 29  |Rk......6}p....)|
000000b0  70 fe 79 c7 9f 80 b6 cb  be 69 a0 b2 94 ff 6e f0  |p.y......i....n.|
000000c0  00 00                                             |..|
000000c2
*/

/* zen maps, testing block restart

file 'zen maps' vol=1 off=315294 t='rsrc' c='RSED' ct=1661722067 mt=1661724316 flag=0x0100 crc=0xe909e41c cptflag=0x0002 lens=1129214,0,277992,0
cpt_decode_lzhrle uncompressed_size=1129214 dstc=0 stopp=1129214
!!!!!! src/mac/compactpro.c:515:TODO: Next block @77418/277992 input, 311702 output
!!!!!! src/mac/compactpro.c:515:TODO: Next block @154080/277992 input, 595322 output
!!!!!! src/mac/compactpro.c:515:TODO: Next block @230612/277992 input, 868998 output

Second block should start at 0x12e6d.

*/
 
int main_XXX_cpt_test(int argc,char **argv) {
  const char *srcpath="test-data/lzh/about_the_music.txt.lzh";
  //srcpath="test-data/lzh/zen_sprites.rsrc.lzh";
  //srcpath="test-data/lzh/read_me_first.txt.lzh";
  srcpath="test-data/lzh/read_me.txt.lzh";
  const int to_unix_text=1;
  void *src=0;
  int srcc=file_read(&src,srcpath);
  if (srcc<0) return 1;
  fprintf(stderr,"%s: Acquired input, %d bytes\n",srcpath,srcc);
  
  struct sr_encoder dst={0};
  if (cpt_decode_lzhrle(&dst,src,srcc,0)<0) {
    fprintf(stderr,"%s: Decode failed\n",srcpath);
  } else {
    fprintf(stderr,"%s: Decode OK, %d bytes output\n",srcpath,dst.c);
    if (to_unix_text) {
      sr_encode_u8(&dst,0x0a);
      char *v=dst.v;
      int i=dst.c;
      for (;i-->0;v++) if (*v==0x0d) *v=0x0a;
    }
    const char *dstpath="decoded.txt";
    if (file_write(dstpath,dst.v,dst.c)<0) {
      fprintf(stderr,"%s: Failed to write output\n",dstpath);
    } else {
      fprintf(stderr,"%s: Wrote decompressed output, %d bytes\n",dstpath,dst.c);
    }
  }
  
  return 0;
}

/* Main.
 */
 
int main(int argc,char **argv) {

  /* Read the command line.
   */
  if ((argc>0)&&argv&&argv[0]&&argv[0][0]) exename=argv[0];
  const char *dstpath=0;
  const char *srcpath=0;
  int argi=1;
  while (argi<argc) {
    const char *arg=argv[argi++];
    if (!arg||!arg[0]) continue;
    
    // Positional?
    if (arg[0]!='-') {
      if (srcpath) {
        fprintf(stderr,"%s: Unexpected argument '%s'\n",exename,arg);
        return 1;
      }
      srcpath=arg;
      continue;
    }
    
    // Known options, grab a la carte by prefix.
    if (!memcmp(arg,"-o",2)) {
      if (dstpath) {
        fprintf(stderr,"%s: Multiple output paths.\n",exename);
        return 1;
      }
      dstpath=arg+2;
      continue;
    }
    
    fprintf(stderr,"%s: Unexpected option '%s'\n",exename,arg);
    return 1;
  }
  if (!dstpath||!srcpath) {
    fprintf(stderr,"%s: Must supply input and output paths.\n",exename);
    return 1;
  }
  
  /* Acquire the input file.
   */
  struct file *src=file_new_read(srcpath,-1);
  if (!src) {
    fprintf(stderr,"%s: Failed to read input file.\n",srcpath);
    return 1;
  }
  
  /* Canonicalize incrementally per path.
   */
  int srcpathc=0;
  while (srcpath[srcpathc]) srcpathc++;
  int sepp=path_split(srcpath,srcpathc);
  const char *base=srcpath+sepp+1;
  int basec=srcpathc-sepp-1;
  while (basec) {
    char sfx[16];
    int sfxc=unmac_normalize_suffix(sfx,sizeof(sfx),base,basec);
    if ((sfxc<1)||(sfxc>sizeof(sfx))) break;
    basec-=sfxc;
    struct file *next=0;
    int err=0;
         if ((sfxc==4)&&!memcmp(sfx,".hqx",4)) err=binhex_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".bin",4)) err=macbinary_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".cpt",4)) err=compactpro_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".sit",4)) err=stuffit_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".img",4)) err=diskimage_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".dmg",4)) err=diskimage_decode_file(&next,src);
    else if ((sfxc==4)&&!memcmp(sfx,".hfs",4)) err=diskimage_decode_file(&next,src);
    if (err<0) {
      if (err!=-2) fprintf(stderr,"%s: Failed to unpack input (at suffix '%.*s').\n",srcpath,sfxc,sfx);
      return 1;
    }
    if (!err) {
      file_del(next);
      break;
    }
    if (next) {
      file_del(src);
      src=next;
    }
  }
  
  /* Compose a list of steps based on (dstpath)'s suffixes.
   */
  int dstpathc=0;
  while (dstpath[dstpathc]) dstpathc++;
  sepp=path_split(dstpath,dstpathc);
  base=dstpath+sepp+1;
  basec=dstpathc-sepp-1;
  #define STEP_LIMIT 16
  struct step {
    char sfx[16];
    int sfxc;
  } stepv[STEP_LIMIT];
  struct step *step=stepv+STEP_LIMIT;
  int stepc=0;
  while (basec&&(stepc<STEP_LIMIT)) {
    struct step *nextstep=step-1;
    nextstep->sfxc=unmac_normalize_suffix(nextstep->sfx,sizeof(nextstep->sfx),base,basec);
    if ((nextstep->sfxc<1)||(nextstep->sfxc>sizeof(nextstep->sfx))) break;
    basec-=nextstep->sfxc;
    step--;
    stepc++;
  }
  #undef STEP_LIMIT
  
  /* Run the collected steps in order.
   */
  for (;stepc-->0;step++) {
    struct file *next=0;
    int err=0;
         if ((step->sfxc==4)&&!memcmp(step->sfx,".hqx",4)) err=binhex_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".bin",4)) err=macbinary_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".cpt",4)) err=compactpro_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".sit",4)) err=stuffit_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".img",4)) err=diskimage_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".dmg",4)) err=diskimage_encode_file(&next,src);
    else if ((step->sfxc==4)&&!memcmp(step->sfx,".hfs",4)) err=diskimage_encode_file(&next,src);
    else fprintf(stderr,"%s: Ignoring unknown suffix '%.*s'\n",dstpath,step->sfxc,step->sfx);
    if (err<0) {
      if (err!=-2) fprintf(stderr,"%s: Unspecified error encoding to '%.*s'\n",srcpath,step->sfxc,step->sfx);
      return 1;
    }
    if (!err) {
      file_del(next);
      break;
    }
    if (next) {
      file_del(src);
      src=next;
    }
  }
  
  /* Now we have the output in (src). Write it out.
   */
  if (file_set_path(src,dstpath,-1)<0) return 1;
  int err=file_write_to_disk(src);
  if (err<0) {
    if (err!=-2) fprintf(stderr,"%s: Failed to write output.\n",src->path);
    return 1;
  }
  return 0;
}
