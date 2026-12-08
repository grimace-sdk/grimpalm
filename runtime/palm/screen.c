#include <string.h>

#include "PalmOS.h"
#include "grimpalm/screen.h"

#define PALM_OS_5_ROM_VERSION 0x05000000

static void open_palmone_libraries(grimpalm_screen *screen) {
    UInt32 version = 0;
    if (FtrGet(pinLibCreator, pinFtrNumVersion, &version) != errNone) {
        return;
    }
    screen->input_area_error =
        PalmOneLibraryOpen(pinLibName, pinLibCreator, &screen->pin_library, &screen->pin_library_loaded);
    if (screen->input_area_error) {
        return;
    }
    screen->input_area_api = GRIMPALM_INPUT_AREA_PALMONE;
    if (FtrGet(statLibCreator, statFtrNumVersion, &version) == errNone) {
        screen->status_bar_error = PalmOneLibraryOpen(statLibName, statLibCreator, &screen->status_library,
                                                      &screen->status_library_loaded);
        screen->status_library_open = screen->status_bar_error == errNone;
    }
}

static void close_palmone_libraries(grimpalm_screen *screen) {
    if (screen->status_library_open) {
        StatLibClose(screen->status_library);
        if (screen->status_library_loaded) {
            SysLibRemove(screen->status_library);
        }
        screen->status_library_open = 0;
    }
    PinLibClose(screen->pin_library);
    if (screen->pin_library_loaded) {
        SysLibRemove(screen->pin_library);
    }
}

void grimpalm_screen_set_input_area(grimpalm_screen *screen, int open) {
    if (screen->input_area_api == GRIMPALM_INPUT_AREA_PALMONE) {
        if (open) {
            if (screen->status_library_open) {
                screen->status_bar_error = StatLibShow(screen->status_library);
            }
            screen->input_area_error = PinSetInputAreaState(screen->pin_library, aiaInputAreaShow);
        } else {
            screen->input_area_error = PinSetInputAreaState(screen->pin_library, aiaInputAreaHide);
            if (screen->status_library_open) {
                screen->status_bar_error = StatLibHide(screen->status_library);
            }
        }
    } else if (screen->input_area_api == GRIMPALM_INPUT_AREA_PINS && screen->form) {
        FrmSetActiveForm(screen->form);
        PINSetInputTriggerState(pinInputTriggerEnabled);
        if (open && screen->pins_version >= pinAPIVersion1_1) {
            screen->status_bar_error = StatShow();
        }
        screen->input_area_error = PINSetInputAreaState(open ? pinInputAreaOpen : pinInputAreaClosed);
        if (!open && screen->pins_version >= pinAPIVersion1_1) {
            screen->status_bar_error = StatHide();
        }
    }
}

int grimpalm_screen_input_area_open(grimpalm_screen *screen) {
    if (screen->input_area_api == GRIMPALM_INPUT_AREA_PALMONE) {
        UInt16 state = PinGetInputAreaState(screen->pin_library);
        return state == aiaInputAreaShow || state == aiaInputAreaLegacyMode;
    }
    if (screen->input_area_api == GRIMPALM_INPUT_AREA_PINS) {
        return PINGetInputAreaState() == pinInputAreaOpen;
    }
    return 1;
}

void grimpalm_screen_refresh(grimpalm_screen *screen) {
    screen->stale = 0;
    Coord extent_x = 160;
    Coord extent_y = 160;
    WinGetDisplayExtent(&extent_x, &extent_y);
    screen->extent_x = extent_x;
    screen->extent_y = extent_y;
    if (screen->form) {
        RectangleType bounds = {{0, 0}, {extent_x, extent_y}};
        WinSetBounds(FrmGetWindowHandle(screen->form), &bounds);
    }
    BitmapType *bitmap = WinGetBitmap(WinGetDisplayWindow());
    Coord width = 0;
    Coord height = 0;
    UInt16 row_bytes = 0;
    BmpGetDimensions(bitmap, &width, &height, &row_bytes);
    UInt32 density = kDensityLow;
    UInt32 format = pixelFormat565;
    UInt32 rom_version = 0;
    FtrGet(sysFtrCreator, sysFtrNumROMVersion, &rom_version);
    if (rom_version >= PALM_OS_5_ROM_VERSION) {
        format = pixelFormat565LE;
        WinScreenGetAttribute(winScreenDensity, &density);
        WinScreenGetAttribute(winScreenPixelFormat, &format);
    }
    screen->pixels = BmpGetBits(bitmap);
    screen->scale = density >= kDensityDouble ? 2 : 1;
    screen->width = extent_x * screen->scale < width ? extent_x * screen->scale : width;
    screen->height = extent_y * screen->scale < height ? extent_y * screen->scale : height;
    screen->stride = row_bytes / 2;
    screen->big_endian = format == pixelFormat565;
}

int grimpalm_screen_changed(grimpalm_screen *screen) {
    Coord extent_x = 0;
    Coord extent_y = 0;
    WinGetDisplayExtent(&extent_x, &extent_y);
    if (!screen->stale && extent_x == screen->extent_x && extent_y == screen->extent_y) {
        return 0;
    }
    grimpalm_screen_refresh(screen);
    return 1;
}

int grimpalm_screen_open(grimpalm_screen *screen, UInt16 formID, int closeInputArea) {
    memset(screen, 0, sizeof(*screen));
    UInt32 depth = 16;
    WinScreenMode(winScreenModeSet, 0, 0, &depth, 0);
    if (FtrGet(pinCreator, pinFtrAPIVersion, &screen->pins_version) == errNone && screen->pins_version) {
        screen->input_area_api = GRIMPALM_INPUT_AREA_PINS;
    } else {
        screen->pins_version = 0;
        open_palmone_libraries(screen);
    }
    screen->form = FrmNewForm(formID, "", 0, 0, 160, 160, false, 0, 0, 0);
    if (screen->form) {
        FrmSetActiveForm(screen->form);
        if (screen->input_area_api == GRIMPALM_INPUT_AREA_PINS) {
            WinSetConstraintsSize(FrmGetWindowHandle(screen->form), 160, 240, pinMaxConstraintSize, 160, 160,
                                  pinMaxConstraintSize);
            FrmSetDIAPolicyAttr(screen->form, frmDIAPolicyCustom);
        }
        FrmDrawForm(screen->form);
    }
    if (closeInputArea) {
        grimpalm_screen_set_input_area(screen, 0);
    }
    grimpalm_screen_refresh(screen);
    return screen->form != 0 && screen->pixels != 0;
}

int grimpalm_screen_handle_event(grimpalm_screen *screen, const EventType *event, int *active) {
    if (!screen->form) {
        return 0;
    }
    WinHandle window = FrmGetWindowHandle(screen->form);
    if (event->eType == winExitEvent && EvtGetPointer(event, 2) == window) {
        *active = 0;
        return 1;
    }
    if (event->eType == winEnterEvent && EvtGetPointer(event, 0) == window) {
        *active = 1;
        if (screen->input_area_api == GRIMPALM_INPUT_AREA_PINS) {
            PINSetInputTriggerState(pinInputTriggerEnabled);
        }
        screen->stale = 1;
        return 1;
    }
    return 0;
}

void grimpalm_screen_close(grimpalm_screen *screen) {
    if (screen->input_area_api == GRIMPALM_INPUT_AREA_PALMONE) {
        grimpalm_screen_set_input_area(screen, 1);
        close_palmone_libraries(screen);
    } else if (screen->input_area_api == GRIMPALM_INPUT_AREA_PINS) {
        if (screen->pins_version >= pinAPIVersion1_1) {
            StatShow();
        }
        PINSetInputTriggerState(pinInputTriggerEnabled);
        PINSetInputAreaState(screen->pins_version >= pinAPIVersion1_1 ? pinInputAreaUser : pinInputAreaOpen);
    }
    FrmCloseAllForms();
    WinScreenMode(winScreenModeSetToDefaults, 0, 0, 0, 0);
    screen->form = 0;
}
