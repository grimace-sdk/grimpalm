#ifndef PALM_EVENT_H
#define PALM_EVENT_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    nilEvent = 0,
    penDownEvent,
    penUpEvent,
    penMoveEvent,
    keyDownEvent,
    winEnterEvent,
    winExitEvent,
    ctlEnterEvent,
    ctlExitEvent,
    ctlSelectEvent,
    ctlRepeatEvent,
    lstEnterEvent,
    lstSelectEvent,
    lstExitEvent,
    popSelectEvent,
    fldEnterEvent,
    fldHeightChangedEvent,
    fldChangedEvent,
    tblEnterEvent,
    tblSelectEvent,
    daySelectEvent,
    menuEvent,
    appStopEvent = 22,
    frmLoadEvent,
    frmOpenEvent,
    frmGotoEvent,
    frmUpdateEvent,
    frmSaveEvent,
    frmCloseEvent,
    frmTitleEnterEvent,
    frmTitleSelectEvent,
    tblExitEvent,
    sclEnterEvent,
    sclExitEvent,
    sclRepeatEvent,
    tsmConfirmEvent = 35,
    tsmFepButtonEvent,
    tsmFepModeEvent,
    keyUpEvent = 0x4000,
    keyHoldEvent = 0x4001,
    winDisplayChangedEvent = 0x4101,
    firstUserEvent = 0x6000,
    lastUserEvent = 0x7FFF
};

#define evtWaitForever -1
#define evtNoWait 0

#define shiftKeyMask 0x0001
#define capsLockMask 0x0002
#define numLockMask 0x0004
#define commandKeyMask 0x0008
#define optionKeyMask 0x0010
#define controlKeyMask 0x0020
#define autoRepeatKeyMask 0x0040
#define doubleTapKeyMask 0x0080
#define poweredOnKeyMask 0x0100

#define vchrPageUp 0x000B
#define vchrPageDown 0x000C
#define vchrLowBattery 0x0101
#define vchrMenu 0x0105
#define vchrLaunch 0x0108
#define vchrFind 0x010A
#define vchrCalc 0x010B
#define vchrAutoOff 0x0114
#define vchrPowerOff 0x011E
#define vchrResetAutoOff 0x012D
#define vchrRockerUp 0x0132
#define vchrRockerDown 0x0133
#define vchrRockerLeft 0x0134
#define vchrRockerRight 0x0135
#define vchrRockerCenter 0x0136
#define vchrHard1 0x0204
#define vchrHard2 0x0205
#define vchrHard3 0x0206
#define vchrHard4 0x0207
#define vchrHardPower 0x0208
#define vchrPalmMin 0x0500
#define vchrNavChange (vchrPalmMin + 3)

#define navBitUp 0x0001
#define navBitDown 0x0002
#define navBitLeft 0x0004
#define navBitRight 0x0008
#define navBitSelect 0x0010
#define navBitsAll 0x001F
#define navChangeUp 0x0100
#define navChangeDown 0x0200
#define navChangeLeft 0x0400
#define navChangeRight 0x0800
#define navChangeSelect 0x1000
#define navChangeBitsAll 0x1F00

#define keyBitPower 0x0001
#define keyBitPageUp 0x0002
#define keyBitPageDown 0x0004
#define keyBitHard1 0x0008
#define keyBitHard2 0x0010
#define keyBitHard3 0x0020
#define keyBitHard4 0x0040
#define keyBitCradle 0x0080
#define keyBitAntenna 0x0100
#define keyBitContrast 0x0200
#define keyBitNavLeft 0x01000000
#define keyBitNavRight 0x02000000
#define keyBitNavSelect 0x04000000
#define keyBitNavLRS 0x07000000
#define keyBitsAll 0xFFFFFFFF

typedef struct EventType {
    UInt16 eType;
    Boolean penDown;
    UInt8 tapCount;
    Int16 screenX;
    Int16 screenY;
    union {
        struct {
            UInt16 datum[8];
        } generic;
        struct {
            PointType start;
            PointType end;
        } penUp;
        struct {
            WChar chr;
            UInt16 keyCode;
            UInt16 modifiers;
        } keyDown;
        struct {
            UInt16 enterWindowHigh;
            UInt16 enterWindowLow;
            UInt16 exitWindowHigh;
            UInt16 exitWindowLow;
        } winEnter;
        struct {
            UInt16 formID;
        } frmLoad;
    } data;
} EventType;

typedef EventType *EventPtr;

void EvtGetEvent(EventType *event, Int32 timeout);
void EvtAddEventToQueue(const EventType *event);
Err EvtResetAutoOffTimer(void);
Boolean EvtEventAvail(void);
Boolean EvtSysEventAvail(Boolean ignorePenUps);
void EvtGetPen(Int16 *pScreenX, Int16 *pScreenY, Boolean *pPenDown);
void EvtGetPenNative(WinHandle winH, Int16 *pScreenX, Int16 *pScreenY, Boolean *pPenDown);
Err EvtFlushPenQueue(void);
Boolean SysHandleEvent(EventType *event);
UInt32 KeyCurrentState(void);
UInt32 KeySetMask(UInt32 keyMask);

void *EvtGetPointer(const EventType *event, unsigned datumIndex);

#ifdef __cplusplus
}
#endif

#endif
