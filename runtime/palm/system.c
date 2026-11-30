#include "PalmOS.h"
#include "grimpalm/call.h"
#include "traps.h"

Err FtrGet(UInt32 creator, UInt16 featureNum, UInt32 *valueP) {
    UInt8 value[4] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, creator);
    grimpalm_push16(&arguments, featureNum);
    grimpalm_push_pointer(&arguments, value);
    Err error = (Err)grimpalm_trap(sysTrapFtrGet, &arguments);
    if (valueP) {
        *valueP = grimpalm_read32(value);
    }
    return error;
}

Err FtrSet(UInt32 creator, UInt16 featureNum, UInt32 newValue) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, creator);
    grimpalm_push16(&arguments, featureNum);
    grimpalm_push32(&arguments, newValue);
    return (Err)grimpalm_trap(sysTrapFtrSet, &arguments);
}

Err FtrUnregister(UInt32 creator, UInt16 featureNum) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, creator);
    grimpalm_push16(&arguments, featureNum);
    return (Err)grimpalm_trap(sysTrapFtrUnregister, &arguments);
}

Err FtrPtrNew(UInt32 creator, UInt16 featureNum, UInt32 size, void **newPtrP) {
    UInt8 pointer[4] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, creator);
    grimpalm_push16(&arguments, featureNum);
    grimpalm_push32(&arguments, size);
    grimpalm_push_pointer(&arguments, pointer);
    Err error = (Err)grimpalm_trap(sysTrapFtrPtrNew, &arguments);
    if (newPtrP) {
        *newPtrP = (void *)grimpalm_read32(pointer);
    }
    return error;
}

Err FtrPtrFree(UInt32 creator, UInt16 featureNum) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, creator);
    grimpalm_push16(&arguments, featureNum);
    return (Err)grimpalm_trap(sysTrapFtrPtrFree, &arguments);
}

UInt16 SysTicksPerSecond(void) {
    return (UInt16)grimpalm_trap(sysTrapSysTicksPerSecond, 0);
}

Int16 SysRandom(Int32 newSeed) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, (UInt32)newSeed);
    return (Int16)grimpalm_trap(sysTrapSysRandom, &arguments);
}

Err SysTaskDelay(Int32 delay) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, (UInt32)delay);
    return (Err)grimpalm_trap(sysTrapSysTaskDelay, &arguments);
}

UInt32 TimGetTicks(void) {
    return grimpalm_trap(sysTrapTimGetTicks, 0);
}

UInt32 TimGetSeconds(void) {
    return grimpalm_trap(sysTrapTimGetSeconds, 0);
}

void TimSecondsToDateTime(UInt32 seconds, DateTimeType *dateTimeP) {
    UInt8 fields[14] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, seconds);
    grimpalm_push_pointer(&arguments, fields);
    grimpalm_trap(sysTrapTimSecondsToDateTime, &arguments);
    dateTimeP->second = (Int16)grimpalm_read16(fields);
    dateTimeP->minute = (Int16)grimpalm_read16(fields + 2);
    dateTimeP->hour = (Int16)grimpalm_read16(fields + 4);
    dateTimeP->day = (Int16)grimpalm_read16(fields + 6);
    dateTimeP->month = (Int16)grimpalm_read16(fields + 8);
    dateTimeP->year = (Int16)grimpalm_read16(fields + 10);
    dateTimeP->weekDay = (Int16)grimpalm_read16(fields + 12);
}

Int16 PrefGetAppPreferences(UInt32 creator, UInt16 id, void *prefs, UInt16 *prefsSize, Boolean saved) {
    UInt8 size[2];
    grimpalm_write16(size, prefsSize ? *prefsSize : 0);
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, creator);
    grimpalm_push16(&arguments, id);
    grimpalm_push_pointer(&arguments, prefs);
    grimpalm_push_pointer(&arguments, size);
    grimpalm_push8(&arguments, saved);
    Int16 version = (Int16)grimpalm_trap(sysTrapPrefGetAppPreferences, &arguments);
    if (prefsSize) {
        *prefsSize = grimpalm_read16(size);
    }
    return version;
}

void PrefSetAppPreferences(UInt32 creator, UInt16 id, Int16 version, const void *prefs, UInt16 prefsSize,
                           Boolean saved) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, creator);
    grimpalm_push16(&arguments, id);
    grimpalm_push16(&arguments, (UInt16)version);
    grimpalm_push_pointer(&arguments, prefs);
    grimpalm_push16(&arguments, prefsSize);
    grimpalm_push8(&arguments, saved);
    grimpalm_trap(sysTrapPrefSetAppPreferences, &arguments);
}

Err SysLibFind(const Char *nameP, UInt16 *refNumP) {
    UInt8 reference[2] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, nameP);
    grimpalm_push_pointer(&arguments, reference);
    Err error = (Err)grimpalm_trap(sysTrapSysLibFind, &arguments);
    *refNumP = grimpalm_read16(reference);
    return error;
}

Err SysLibLoad(UInt32 libType, UInt32 libCreator, UInt16 *refNumP) {
    UInt8 reference[2] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, libType);
    grimpalm_push32(&arguments, libCreator);
    grimpalm_push_pointer(&arguments, reference);
    Err error = (Err)grimpalm_trap(sysTrapSysLibLoad, &arguments);
    *refNumP = grimpalm_read16(reference);
    return error;
}

Err SysLibRemove(UInt16 refNum) {
    grimpalm_arguments arguments = {0};
    grimpalm_push16(&arguments, refNum);
    return (Err)grimpalm_trap(sysTrapSysLibRemove, &arguments);
}
