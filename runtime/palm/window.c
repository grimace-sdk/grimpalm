#include "PalmOS.h"
#include "grimpalm/call.h"
#include "traps.h"

static void rectangle_to_68k(UInt8 *destination, const RectangleType *rectangle) {
    grimpalm_write16(destination, (UInt16)rectangle->topLeft.x);
    grimpalm_write16(destination + 2, (UInt16)rectangle->topLeft.y);
    grimpalm_write16(destination + 4, (UInt16)rectangle->extent.x);
    grimpalm_write16(destination + 6, (UInt16)rectangle->extent.y);
}

static void rectangle_from_68k(RectangleType *rectangle, const UInt8 *source) {
    rectangle->topLeft.x = (Coord)grimpalm_read16(source);
    rectangle->topLeft.y = (Coord)grimpalm_read16(source + 2);
    rectangle->extent.x = (Coord)grimpalm_read16(source + 4);
    rectangle->extent.y = (Coord)grimpalm_read16(source + 6);
}

WinHandle WinGetDisplayWindow(void) {
    return (WinHandle)grimpalm_trap_pointer(sysTrapWinGetDisplayWindow, 0);
}

WinHandle WinGetDrawWindow(void) {
    return (WinHandle)grimpalm_trap_pointer(sysTrapWinGetDrawWindow, 0);
}

WinHandle WinGetActiveWindow(void) {
    return (WinHandle)grimpalm_trap_pointer(sysTrapWinGetActiveWindow, 0);
}

WinHandle WinSetDrawWindow(WinHandle winHandle) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, winHandle);
    return (WinHandle)grimpalm_trap_pointer(sysTrapWinSetDrawWindow, &arguments);
}

BitmapType *WinGetBitmap(WinHandle winHandle) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, winHandle);
    return (BitmapType *)grimpalm_trap_pointer(sysTrapWinGetBitmap, &arguments);
}

void WinGetBounds(WinHandle winHandle, RectangleType *rP) {
    UInt8 bounds[8] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, winHandle);
    grimpalm_push_pointer(&arguments, bounds);
    grimpalm_trap(sysTrapWinGetBounds, &arguments);
    rectangle_from_68k(rP, bounds);
}

void WinSetBounds(WinHandle winHandle, const RectangleType *rP) {
    UInt8 bounds[8];
    rectangle_to_68k(bounds, rP);
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, winHandle);
    grimpalm_push_pointer(&arguments, bounds);
    grimpalm_trap(sysTrapWinSetBounds, &arguments);
}

void WinGetDisplayExtent(Coord *extentX, Coord *extentY) {
    UInt8 x[2] = {0};
    UInt8 y[2] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, x);
    grimpalm_push_pointer(&arguments, y);
    grimpalm_trap(sysTrapWinGetDisplayExtent, &arguments);
    *extentX = (Coord)grimpalm_read16(x);
    *extentY = (Coord)grimpalm_read16(y);
}

void WinEraseWindow(void) {
    grimpalm_trap(sysTrapWinEraseWindow, 0);
}

void WinDrawChars(const Char *chars, Int16 length, Coord x, Coord y) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, chars);
    grimpalm_push16(&arguments, (UInt16)length);
    grimpalm_push16(&arguments, (UInt16)x);
    grimpalm_push16(&arguments, (UInt16)y);
    grimpalm_trap(sysTrapWinDrawChars, &arguments);
}

void WinPushDrawState(void) {
    grimpalm_trap(sysTrapWinPushDrawState, 0);
}

void WinPopDrawState(void) {
    grimpalm_trap(sysTrapWinPopDrawState, 0);
}

Err WinScreenMode(WinScreenModeOperation operation, UInt32 *widthP, UInt32 *heightP, UInt32 *depthP,
                  Boolean *enableColorP) {
    UInt8 width[4];
    UInt8 height[4];
    UInt8 depth[4];
    UInt8 colour[2];
    grimpalm_write32(width, widthP ? *widthP : 0);
    grimpalm_write32(height, heightP ? *heightP : 0);
    grimpalm_write32(depth, depthP ? *depthP : 0);
    colour[0] = enableColorP ? *enableColorP : 0;
    colour[1] = 0;
    grimpalm_arguments arguments = {0};
    grimpalm_push8(&arguments, (UInt8)operation);
    grimpalm_push_pointer(&arguments, widthP ? width : 0);
    grimpalm_push_pointer(&arguments, heightP ? height : 0);
    grimpalm_push_pointer(&arguments, depthP ? depth : 0);
    grimpalm_push_pointer(&arguments, enableColorP ? colour : 0);
    Err error = (Err)grimpalm_trap(sysTrapWinScreenMode, &arguments);
    if (widthP) {
        *widthP = grimpalm_read32(width);
    }
    if (heightP) {
        *heightP = grimpalm_read32(height);
    }
    if (depthP) {
        *depthP = grimpalm_read32(depth);
    }
    if (enableColorP) {
        *enableColorP = colour[0];
    }
    return error;
}

UInt8 *WinScreenLock(WinLockInitType initMode) {
    grimpalm_arguments arguments = {0};
    grimpalm_push8(&arguments, (UInt8)initMode);
    return (UInt8 *)grimpalm_trap_pointer(sysTrapWinScreenLock, &arguments);
}

void WinScreenUnlock(void) {
    grimpalm_trap(sysTrapWinScreenUnlock, 0);
}

Err WinScreenGetAttribute(WinScreenAttrType selector, UInt32 *attrP) {
    UInt8 value[4] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push8(&arguments, (UInt8)selector);
    grimpalm_push_pointer(&arguments, value);
    Err error = (Err)grimpalm_selector_trap(sysTrapHighDensityDispatch, HDSelectorWinScreenGetAttribute, &arguments);
    *attrP = grimpalm_read32(value);
    return error;
}

UInt16 WinSetCoordinateSystem(UInt16 coordinateSystem) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, coordinateSystem);
    return (UInt16)grimpalm_selector_trap(sysTrapHighDensityDispatch, HDSelectorWinSetCoordinateSystem, &arguments);
}

UInt16 WinGetCoordinateSystem(void) {
    return (UInt16)grimpalm_selector_trap(sysTrapHighDensityDispatch, HDSelectorWinGetCoordinateSystem, 0);
}

Err WinSetConstraintsSize(WinHandle winHandle, Coord minH, Coord prefH, Coord maxH, Coord minW, Coord prefW,
                          Coord maxW) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, winHandle);
    grimpalm_push16(&arguments, (UInt16)minH);
    grimpalm_push16(&arguments, (UInt16)prefH);
    grimpalm_push16(&arguments, (UInt16)maxH);
    grimpalm_push16(&arguments, (UInt16)minW);
    grimpalm_push16(&arguments, (UInt16)prefW);
    grimpalm_push16(&arguments, (UInt16)maxW);
    return (Err)grimpalm_selector_trap(sysTrapPinsDispatch, pinWinSetConstraintsSize, &arguments);
}

BitmapType *BmpCreate(Coord width, Coord height, UInt8 depth, void *colorTableP, UInt16 *errorP) {
    UInt8 error[2] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, (UInt16)width);
    grimpalm_push16(&arguments, (UInt16)height);
    grimpalm_push8(&arguments, depth);
    grimpalm_push_pointer(&arguments, colorTableP);
    grimpalm_push_pointer(&arguments, error);
    BitmapType *bitmap = (BitmapType *)grimpalm_trap_pointer(sysTrapBmpCreate, &arguments);
    if (errorP) {
        *errorP = grimpalm_read16(error);
    }
    return bitmap;
}

Err BmpDelete(BitmapType *bitmapP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, bitmapP);
    return (Err)grimpalm_trap(sysTrapBmpDelete, &arguments);
}

void *BmpGetBits(BitmapType *bitmapP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, bitmapP);
    return grimpalm_trap_pointer(sysTrapBmpGetBits, &arguments);
}

void BmpGetDimensions(const BitmapType *bitmapP, Coord *widthP, Coord *heightP, UInt16 *rowBytesP) {
    UInt8 width[2] = {0};
    UInt8 height[2] = {0};
    UInt8 row_bytes[2] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, bitmapP);
    grimpalm_push_pointer(&arguments, widthP ? width : 0);
    grimpalm_push_pointer(&arguments, heightP ? height : 0);
    grimpalm_push_pointer(&arguments, rowBytesP ? row_bytes : 0);
    grimpalm_trap(sysTrapBmpGetDimensions, &arguments);
    if (widthP) {
        *widthP = (Coord)grimpalm_read16(width);
    }
    if (heightP) {
        *heightP = (Coord)grimpalm_read16(height);
    }
    if (rowBytesP) {
        *rowBytesP = grimpalm_read16(row_bytes);
    }
}

UInt8 BmpGetBitDepth(const BitmapType *bitmapP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, bitmapP);
    return (UInt8)grimpalm_trap(sysTrapBmpGetBitDepth, &arguments);
}

UInt16 BmpGetDensity(const BitmapType *bitmapP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, bitmapP);
    return (UInt16)grimpalm_selector_trap(sysTrapHighDensityDispatch, HDSelectorBmpGetDensity, &arguments);
}

UInt8 BmpGetVersion(const BitmapType *bitmapP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, bitmapP);
    return (UInt8)grimpalm_selector_trap(sysTrapHighDensityDispatch, HDSelectorBmpGetVersion, &arguments);
}

FormType *FrmNewForm(UInt16 formID, const Char *titleStrP, Coord x, Coord y, Coord width, Coord height,
                     Boolean modal, UInt16 defaultButton, UInt16 helpRscID, UInt16 menuRscID) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, formID);
    grimpalm_push_pointer(&arguments, titleStrP);
    grimpalm_push16(&arguments, (UInt16)x);
    grimpalm_push16(&arguments, (UInt16)y);
    grimpalm_push16(&arguments, (UInt16)width);
    grimpalm_push16(&arguments, (UInt16)height);
    grimpalm_push8(&arguments, modal);
    grimpalm_push16(&arguments, defaultButton);
    grimpalm_push16(&arguments, helpRscID);
    grimpalm_push16(&arguments, menuRscID);
    return (FormType *)grimpalm_trap_pointer(sysTrapFrmNewForm, &arguments);
}

void FrmDeleteForm(FormType *formP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, formP);
    grimpalm_trap(sysTrapFrmDeleteForm, &arguments);
}

void FrmSetActiveForm(FormType *formP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, formP);
    grimpalm_trap(sysTrapFrmSetActiveForm, &arguments);
}

FormType *FrmGetActiveForm(void) {
    return (FormType *)grimpalm_trap_pointer(sysTrapFrmGetActiveForm, 0);
}

WinHandle FrmGetWindowHandle(const FormType *formP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, formP);
    return (WinHandle)grimpalm_trap_pointer(sysTrapFrmGetWindowHandle, &arguments);
}

void FrmCloseAllForms(void) {
    grimpalm_trap(sysTrapFrmCloseAllForms, 0);
}

void FrmDrawForm(FormType *formP) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, formP);
    grimpalm_trap(sysTrapFrmDrawForm, &arguments);
}

UInt16 FrmAlert(UInt16 alertID) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, alertID);
    return (UInt16)grimpalm_trap(sysTrapFrmAlert, &arguments);
}

UInt16 FrmCustomAlert(UInt16 alertID, const Char *s1, const Char *s2, const Char *s3) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, alertID);
    grimpalm_push_pointer(&arguments, s1 ? s1 : "");
    grimpalm_push_pointer(&arguments, s2 ? s2 : "");
    grimpalm_push_pointer(&arguments, s3 ? s3 : "");
    return (UInt16)grimpalm_trap(sysTrapFrmCustomAlert, &arguments);
}

Err FrmSetDIAPolicyAttr(FormType *formP, UInt16 diaPolicy) {
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, formP);
    grimpalm_push16(&arguments, diaPolicy);
    return (Err)grimpalm_selector_trap(sysTrapPinsDispatch, pinFrmSetDIAPolicyAttr, &arguments);
}

UInt16 PINGetInputAreaState(void) {
    return (UInt16)grimpalm_selector_trap(sysTrapPinsDispatch, pinPINGetInputAreaState, 0);
}

Err PINSetInputAreaState(UInt16 state) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, state);
    return (Err)grimpalm_selector_trap(sysTrapPinsDispatch, pinPINSetInputAreaState, &arguments);
}

UInt16 PINGetInputTriggerState(void) {
    return (UInt16)grimpalm_selector_trap(sysTrapPinsDispatch, pinPINGetInputTriggerState, 0);
}

Err PINSetInputTriggerState(UInt16 state) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, state);
    return (Err)grimpalm_selector_trap(sysTrapPinsDispatch, pinPINSetInputTriggerState, &arguments);
}

Err StatGetAttribute(UInt16 selector, UInt32 *dataP) {
    UInt8 value[4] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, selector);
    grimpalm_push_pointer(&arguments, value);
    Err error = (Err)grimpalm_selector_trap(sysTrapPinsDispatch, pinStatGetAttribute, &arguments);
    *dataP = grimpalm_read32(value);
    return error;
}

Err StatHide(void) {
    return (Err)grimpalm_selector_trap(sysTrapPinsDispatch, pinStatHide, 0);
}

Err StatShow(void) {
    return (Err)grimpalm_selector_trap(sysTrapPinsDispatch, pinStatShow, 0);
}
