#ifndef PALM_BITMAP_H
#define PALM_BITMAP_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    pixelFormatIndexed,
    pixelFormat565,
    pixelFormat565LE,
    pixelFormatIndexedLE
} PixelFormatType;

void *BmpGetBits(BitmapType *bitmapP);
void BmpGetDimensions(const BitmapType *bitmapP, Coord *widthP, Coord *heightP, UInt16 *rowBytesP);
UInt8 BmpGetBitDepth(const BitmapType *bitmapP);
UInt16 BmpGetDensity(const BitmapType *bitmapP);
UInt8 BmpGetVersion(const BitmapType *bitmapP);

#ifdef __cplusplus
}
#endif

#endif
