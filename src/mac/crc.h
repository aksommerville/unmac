/* crc.h
 * CRC functions for MacBinary (we use) and BinHex (we don't use), written by Robert Leslie in the 90s.
 */
 
#ifndef CRC_H
#define CRC_H

unsigned short crc_binh(register const unsigned char *ptr, register int count, register unsigned short crc);
unsigned short crc_macb(register const unsigned char *ptr, register int count, register unsigned short crc);

#endif
