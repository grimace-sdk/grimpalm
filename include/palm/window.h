#ifndef PALM_WINDOW_H
#define PALM_WINDOW_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    winScreenModeGetDefaults,
    winScreenModeGet,
    winScreenModeSetToDefaults,
    winScreenModeSet,
    winScreenModeGetSupportedDepths,
    winScreenModeGetSupportsColor
} WinScreenModeOperation;

typedef enum {
    winLockCopy,
    winLockErase,
    winLockDontCare
} WinLockInitType;

typedef enum {
    winScreenWidth,
    winScreenHeight,
    winScreenRowBytes,
    winScreenDepth,
    winScreenAllDepths,
    winScreenDensity,
    winScreenPixelFormat,
    winScreenResolutionX,
    winScreenResolutionY
} WinScreenAttrType;

#define kCoordinatesNative 0
#define kCoordinatesStandard 72
#define kCoordinatesOneAndAHalf 108
#define kCoordinatesDouble 144
#define kCoordinatesTriple 216
#define kCoordinatesQuadruple 288

#define kDensityLow 72
#define kDensityOneAndAHalf 108
#define kDensityDouble 144
#define kDensityTriple 216
#define kDensityQuadruple 288

WinHandle WinGetDisplayWindow(void);
WinHandle WinGetDrawWindow(void);
WinHandle WinSetDrawWindow(WinHandle winHandle);
WinHandle WinGetActiveWindow(void);
BitmapType *WinGetBitmap(WinHandle winHandle);
void WinGetBounds(WinHandle winHandle, RectangleType *rP);
void WinSetBounds(WinHandle winHandle, const RectangleType *rP);
void WinGetDisplayExtent(Coord *extentX, Coord *extentY);
void WinEraseWindow(void);
void WinDrawChars(const Char *chars, Int16 length, Coord x, Coord y);
void WinPushDrawState(void);
void WinPopDrawState(void);
Err WinScreenMode(WinScreenModeOperation operation, UInt32 *widthP, UInt32 *heightP, UInt32 *depthP,
                  Boolean *enableColorP);
UInt8 *WinScreenLock(WinLockInitType initMode);
void WinScreenUnlock(void);
Err WinScreenGetAttribute(WinScreenAttrType selector, UInt32 *attrP);
UInt16 WinSetCoordinateSystem(UInt16 coordinateSystem);
UInt16 WinGetCoordinateSystem(void);
Err WinSetConstraintsSize(WinHandle winHandle, Coord minH, Coord prefH, Coord maxH, Coord minW, Coord prefW,
                          Coord maxW);

#ifdef __cplusplus
}
#endif

#endif
