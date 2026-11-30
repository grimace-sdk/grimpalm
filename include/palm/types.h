#ifndef PALM_TYPES_H
#define PALM_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef int8_t Int8;
typedef uint8_t UInt8;
typedef int16_t Int16;
typedef uint16_t UInt16;
typedef int32_t Int32;
typedef uint32_t UInt32;
typedef uint8_t Boolean;
typedef char Char;
typedef uint16_t WChar;
typedef uint16_t Err;
typedef int16_t Coord;
typedef void *MemPtr;
typedef struct _opaque *MemHandle;
typedef uint32_t LocalID;
typedef void *DmOpenRef;
typedef uint32_t DmResType;
typedef uint16_t DmResID;
typedef struct WindowType *WinHandle;
typedef struct BitmapType BitmapType;
typedef BitmapType *BitmapPtr;
typedef struct FormType FormType;
typedef FormType *FormPtr;
typedef uint8_t IndexedColorType;

#define errNone 0

#define PALM_CODE(a, b, c, d) \
    (((uint32_t)(uint8_t)(a) << 24) | ((uint32_t)(uint8_t)(b) << 16) | ((uint32_t)(uint8_t)(c) << 8) | (uint32_t)(uint8_t)(d))

typedef struct PointType {
    Coord x;
    Coord y;
} PointType;

typedef struct RectangleType {
    PointType topLeft;
    PointType extent;
} RectangleType;

typedef RectangleType *RectanglePtr;

typedef struct RGBColorType {
    UInt8 index;
    UInt8 r;
    UInt8 g;
    UInt8 b;
} RGBColorType;

#endif
