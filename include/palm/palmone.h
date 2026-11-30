#ifndef PALM_PALMONE_H
#define PALM_PALMONE_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define pinLibName "PinLib"
#define pinLibCreator PALM_CODE('p', 'i', 'n', 'M')
#define pinFtrNumVersion 0

#define aiaInputAreaNone 0
#define aiaInputAreaShow 1
#define aiaInputAreaHide 2
#define aiaInputAreaLegacyMode 3
#define aiaInputAreaFullScreen 4

#define sysNotifyAiaEvent PALM_CODE('A', 'i', 'a', 'n')
#define aiaExtentChangedEvent (firstUserEvent + 2)

#define statLibName "StatusBarMgrLib"
#define statLibCreator PALM_CODE('s', 'B', 'a', 'r')
#define statFtrNumVersion 0

#define statLibAttrExists 0
#define statLibAttrBarVisible 1
#define statLibAttrDimension 2

#define smartApplicationResource PALM_CODE('S', 'm', 'r', 't')
#define smartApplicationAIAAware 1
#define smartApplicationRotateAware 2

Err PinLibOpen(UInt16 refNum);
Err PinLibClose(UInt16 refNum);
UInt16 PinGetInputAreaState(UInt16 refNum);
Err PinSetInputAreaState(UInt16 refNum, UInt16 state);
void PinResetInputState(UInt16 refNum);

Err StatLibOpen(UInt16 refNum);
Err StatLibClose(UInt16 refNum);
Err StatLibGetAttribute(UInt16 refNum, UInt8 selector, UInt32 *dataP);
Err StatLibHide(UInt16 refNum);
Err StatLibShow(UInt16 refNum);

Err PalmOneLibraryOpen(const Char *name, UInt32 creator, UInt16 *refNumP, Boolean *loadedP);

#ifdef __cplusplus
}
#endif

#endif
