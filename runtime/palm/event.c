#include "PalmOS.h"
#include "grimpalm/call.h"
#include "traps.h"

#define EVENT_SIZE 24

static void event_from_68k(EventType *event, const UInt8 *source) {
    event->eType = grimpalm_read16(source);
    event->penDown = source[2];
    event->tapCount = source[3];
    event->screenX = (Int16)grimpalm_read16(source + 4);
    event->screenY = (Int16)grimpalm_read16(source + 6);
    for (unsigned index = 0; index < 8; index++) {
        event->data.generic.datum[index] = grimpalm_read16(source + 8 + index * 2);
    }
}

static void event_to_68k(UInt8 *destination, const EventType *event) {
    grimpalm_write16(destination, event->eType);
    destination[2] = event->penDown;
    destination[3] = event->tapCount;
    grimpalm_write16(destination + 4, (UInt16)event->screenX);
    grimpalm_write16(destination + 6, (UInt16)event->screenY);
    for (unsigned index = 0; index < 8; index++) {
        grimpalm_write16(destination + 8 + index * 2, event->data.generic.datum[index]);
    }
}

void *EvtGetPointer(const EventType *event, unsigned datumIndex) {
    return (void *)(((UInt32)event->data.generic.datum[datumIndex] << 16) | event->data.generic.datum[datumIndex + 1]);
}

void EvtGetEvent(EventType *event, Int32 timeout) {
    UInt8 buffer[EVENT_SIZE] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, buffer);
    grimpalm_push32(&arguments, (UInt32)timeout);
    grimpalm_trap(sysTrapEvtGetEvent, &arguments);
    event_from_68k(event, buffer);
}

void EvtAddEventToQueue(const EventType *event) {
    UInt8 buffer[EVENT_SIZE];
    event_to_68k(buffer, event);
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, buffer);
    grimpalm_trap(sysTrapEvtAddEventToQueue, &arguments);
}

Boolean SysHandleEvent(EventType *event) {
    UInt8 buffer[EVENT_SIZE];
    event_to_68k(buffer, event);
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, buffer);
    Boolean handled = (Boolean)grimpalm_trap(sysTrapSysHandleEvent, &arguments);
    event_from_68k(event, buffer);
    return handled;
}

Err EvtResetAutoOffTimer(void) {
    return (Err)grimpalm_trap(sysTrapEvtResetAutoOffTimer, 0);
}

Boolean EvtEventAvail(void) {
    return (Boolean)grimpalm_trap(sysTrapEvtEventAvail, 0);
}

Boolean EvtSysEventAvail(Boolean ignorePenUps) {
    grimpalm_arguments arguments = {0};
    grimpalm_push8(&arguments, ignorePenUps);
    return (Boolean)grimpalm_trap(sysTrapEvtSysEventAvail, &arguments);
}

void EvtGetPen(Int16 *pScreenX, Int16 *pScreenY, Boolean *pPenDown) {
    UInt8 x[2] = {0};
    UInt8 y[2] = {0};
    UInt8 down[2] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, x);
    grimpalm_push_pointer(&arguments, y);
    grimpalm_push_pointer(&arguments, down);
    grimpalm_trap(sysTrapEvtGetPen, &arguments);
    *pScreenX = (Int16)grimpalm_read16(x);
    *pScreenY = (Int16)grimpalm_read16(y);
    *pPenDown = down[0];
}

void EvtGetPenNative(WinHandle winH, Int16 *pScreenX, Int16 *pScreenY, Boolean *pPenDown) {
    UInt8 x[2] = {0};
    UInt8 y[2] = {0};
    UInt8 down[2] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, winH);
    grimpalm_push_pointer(&arguments, x);
    grimpalm_push_pointer(&arguments, y);
    grimpalm_push_pointer(&arguments, down);
    grimpalm_selector_trap(sysTrapHighDensityDispatch, HDSelectorEvtGetPenNative, &arguments);
    *pScreenX = (Int16)grimpalm_read16(x);
    *pScreenY = (Int16)grimpalm_read16(y);
    *pPenDown = down[0];
}

Err EvtFlushPenQueue(void) {
    return (Err)grimpalm_trap(sysTrapEvtFlushPenQueue, 0);
}

UInt32 KeyCurrentState(void) {
    return grimpalm_trap(sysTrapKeyCurrentState, 0);
}

UInt32 KeySetMask(UInt32 keyMask) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, keyMask);
    return grimpalm_trap(sysTrapKeySetMask, &arguments);
}
