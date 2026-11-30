#include "PalmOS.h"
#include "grimpalm/call.h"
#include "traps.h"

#define PIN_GET_INPUT_AREA_STATE (sysLibTrapCustom + 17)
#define PIN_SET_INPUT_AREA_STATE (sysLibTrapCustom + 18)
#define PIN_RESET_INPUT_STATE (sysLibTrapCustom + 24)
#define STAT_GET_ATTRIBUTE (sysLibTrapCustom)
#define STAT_HIDE (sysLibTrapCustom + 1)
#define STAT_SHOW (sysLibTrapCustom + 2)

static UInt32 library_call(UInt16 trap, UInt16 refNum) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, refNum);
    return grimpalm_library_trap(trap, &arguments);
}

Err PinLibOpen(UInt16 refNum) {
    return (Err)library_call(sysLibTrapOpen, refNum);
}

Err PinLibClose(UInt16 refNum) {
    return (Err)library_call(sysLibTrapClose, refNum);
}

UInt16 PinGetInputAreaState(UInt16 refNum) {
    return (UInt16)library_call(PIN_GET_INPUT_AREA_STATE, refNum);
}

Err PinSetInputAreaState(UInt16 refNum, UInt16 state) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, refNum);
    grimpalm_push16(&arguments, state);
    return (Err)grimpalm_library_trap(PIN_SET_INPUT_AREA_STATE, &arguments);
}

void PinResetInputState(UInt16 refNum) {
    library_call(PIN_RESET_INPUT_STATE, refNum);
}

Err StatLibOpen(UInt16 refNum) {
    return (Err)library_call(sysLibTrapOpen, refNum);
}

Err StatLibClose(UInt16 refNum) {
    return (Err)library_call(sysLibTrapClose, refNum);
}

Err StatLibGetAttribute(UInt16 refNum, UInt8 selector, UInt32 *dataP) {
    UInt8 value[4] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, refNum);
    grimpalm_push8(&arguments, selector);
    grimpalm_push_pointer(&arguments, value);
    Err error = (Err)grimpalm_library_trap(STAT_GET_ATTRIBUTE, &arguments);
    *dataP = grimpalm_read32(value);
    return error;
}

Err StatLibHide(UInt16 refNum) {
    return (Err)library_call(STAT_HIDE, refNum);
}

Err StatLibShow(UInt16 refNum) {
    return (Err)library_call(STAT_SHOW, refNum);
}

Err PalmOneLibraryOpen(const Char *name, UInt32 creator, UInt16 *refNumP, Boolean *loadedP) {
    *loadedP = false;
    Err error = SysLibFind(name, refNumP);
    if (error) {
        error = SysLibLoad(sysFileTLibrary, creator, refNumP);
        if (error) {
            return error;
        }
        *loadedP = true;
    }
    error = (Err)library_call(sysLibTrapOpen, *refNumP);
    if (error && *loadedP) {
        SysLibRemove(*refNumP);
        *loadedP = false;
    }
    return error;
}
