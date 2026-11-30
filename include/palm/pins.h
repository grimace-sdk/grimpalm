#ifndef PALM_PINS_H
#define PALM_PINS_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define pinCreator PALM_CODE('p', 'i', 'n', 's')
#define pinFtrAPIVersion 1
#define pinAPIVersion1_0 0x01000000
#define pinAPIVersion1_1 0x01103000
#define pinAPIVersion2_0 0x02003000
#define pinMaxConstraintSize 0x7FFF

#define grfFtrInputAreaFlagDynamic 0x00000001
#define grfFtrInputAreaFlagLiveInk 0x00000002
#define grfFtrInputAreaFlagCollapsible 0x00000004

enum {
    pinInputAreaOpen,
    pinInputAreaClosed,
    pinInputAreaNone,
    pinInputAreaUser = 5
};

enum {
    pinInputTriggerEnabled,
    pinInputTriggerDisabled,
    pinInputTriggerNone
};

#define statAttrBarVisible 0
#define statAttrDimension 1

UInt16 PINGetInputAreaState(void);
Err PINSetInputAreaState(UInt16 state);
UInt16 PINGetInputTriggerState(void);
Err PINSetInputTriggerState(UInt16 state);
Err StatGetAttribute(UInt16 selector, UInt32 *dataP);
Err StatHide(void);
Err StatShow(void);

#ifdef __cplusplus
}
#endif

#endif
