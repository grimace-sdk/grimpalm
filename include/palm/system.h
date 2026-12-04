#ifndef PALM_SYSTEM_H
#define PALM_SYSTEM_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define sysFileCSystem PALM_CODE('p', 's', 'y', 's')
#define sysFtrCreator sysFileCSystem
#define sysFtrNumROMVersion 1
#define sysFtrNumProcessorID 2
#define sysFtrNumDisplayDepth 7
#define sysFtrNumWinVersion 24
#define sysFtrNumInputAreaFlags 26

#define sysFtrNumProcessorMask 0xFFFF0000
#define sysFtrNumProcessor328 0x00010000
#define sysFtrNumProcessorEZ 0x00020000
#define sysFtrNumProcessorVZ 0x00030000
#define sysFtrNumProcessorSuperVZ 0x00040000
#define sysFtrNumProcessorARM720T 0x00100000
#define sysFtrNumProcessorARM7TDMI 0x00110000
#define sysFtrNumProcessorARM920T 0x00120000
#define sysFtrNumProcessorARM922T 0x00130000
#define sysFtrNumProcessorARM925 0x00140000
#define sysFtrNumProcessorStrongARM 0x00150000
#define sysFtrNumProcessorXscale 0x00160000
#define sysFtrNumProcessorARM710A 0x00170000
#define sysFtrNumProcessorARM925T 0x00180000
#define sysFtrNumProcessorx86 0x01000000
#define sysFtrNumProcessorIsARM(value) (((value) & 0x00F00000) != 0)

#define sysMakeROMVersion(major, minor, fix, stage, build) \
    ((((UInt32)(major) & 0xFF) << 24) | (((UInt32)(minor) & 0x0F) << 20) | (((UInt32)(fix) & 0x0F) << 16) | \
     (((UInt32)(stage) & 0x0F) << 12) | ((UInt32)(build) & 0x0FFF))

#define sysAppLaunchCmdNormalLaunch 0
#define sysAppLaunchCmdFind 1
#define sysAppLaunchCmdGoTo 2
#define sysAppLaunchCmdSyncNotify 3
#define sysAppLaunchCmdTimeChange 4
#define sysAppLaunchCmdSystemReset 5
#define sysAppLaunchCmdAlarmTriggered 6
#define sysAppLaunchCmdDisplayAlarm 7
#define sysAppLaunchCmdPanelCalledFromApp 13
#define sysAppLaunchCmdReturnFromPanel 14
#define sysAppLaunchCmdNotify 50

#define sysAppLaunchFlagNewThread 0x01
#define sysAppLaunchFlagNewStack 0x02
#define sysAppLaunchFlagNewGlobals 0x04
#define sysAppLaunchFlagUIApp 0x08
#define sysAppLaunchFlagSubCall 0x10

#define ftrErrorClass 0x0C00
#define ftrErrNoSuchFeature (ftrErrorClass | 2)
#define ftrErrAlreadyExists (ftrErrorClass | 3)

Err FtrGet(UInt32 creator, UInt16 featureNum, UInt32 *valueP);
Err FtrSet(UInt32 creator, UInt16 featureNum, UInt32 newValue);
Err FtrUnregister(UInt32 creator, UInt16 featureNum);
Err FtrPtrNew(UInt32 creator, UInt16 featureNum, UInt32 size, void **newPtrP);
Err FtrPtrFree(UInt32 creator, UInt16 featureNum);

#define sysErrLibNotFound 0x050A
#define sysFileTLibrary PALM_CODE('l', 'i', 'b', 'r')

Err SysLibFind(const Char *nameP, UInt16 *refNumP);
Err SysLibLoad(UInt32 libType, UInt32 libCreator, UInt16 *refNumP);
Err SysLibRemove(UInt16 refNum);

UInt16 SysTicksPerSecond(void);
Int16 SysRandom(Int32 newSeed);
Err SysTaskDelay(Int32 delay);

#ifdef __cplusplus
}
#endif

#endif
