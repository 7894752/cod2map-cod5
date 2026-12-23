/* zlib_prefix.h -- the zlib 1.1.4 entry points linked into the tools carry a version prefix */

#ifndef ZLIB_PREFIX_H
#define ZLIB_PREFIX_H

#define adler32                 z_1_1_4_adler32
#define crc32                   z_1_1_4_crc32
#define get_crc_table           z_1_1_4_get_crc_table
#define inflate                 z_1_1_4_inflate
#define inflateEnd              z_1_1_4_inflateEnd
#define inflateReset            z_1_1_4_inflateReset
#define inflateInit_            z_1_1_4_inflateInit_
#define inflateInit2_           z_1_1_4_inflateInit2_
#define inflateSetDictionary    z_1_1_4_inflateSetDictionary
#define inflateSync             z_1_1_4_inflateSync
#define inflateSyncPoint        z_1_1_4_inflateSyncPoint
#define zcalloc                 z_1_1_4_zcalloc
#define zcfree                  z_1_1_4_zcfree
#define inflate_fast            z_1_1_4_inflate_fast

#endif /* ZLIB_PREFIX_H */
