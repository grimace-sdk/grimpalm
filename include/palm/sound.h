#ifndef PALM_SOUND_H
#define PALM_SOUND_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef UInt32 SndStreamRef;
typedef Int8 SndStreamMode;
typedef Int8 SndStreamWidth;
typedef Int16 SndSampleType;
typedef Err (*SndStreamBufferCallback)(void *userData, SndStreamRef channel, void *buffer, UInt32 frameCount);

enum {
    sndInput,
    sndOutput
};

enum {
    sndMono,
    sndStereo
};

enum {
    sndInt8 = 0x01,
    sndUInt8 = 0x11,
    sndInt16Big = 0x02,
    sndInt16Little = 0x12,
    sndInt32Big = 0x04,
    sndInt32Little = 0x14,
    sndInt16 = sndInt16Little,
    sndInt32 = sndInt32Little
};

enum {
    sndInfo = 1,
    sndWarning,
    sndError,
    sndStartUp,
    sndAlarm,
    sndConfirmation,
    sndClick
};

#define sndSystemVolume -1
#define sndGameVolume -2
#define sndAlarmVolume -3
#define sndStreamVolumeUnity 1024

Err SndStreamCreate(SndStreamRef *channel, SndStreamMode mode, UInt32 sampleRate, SndSampleType type,
                    SndStreamWidth width, SndStreamBufferCallback callback, void *userData, UInt32 bufferFrames,
                    Boolean armNative);
Err SndStreamDelete(SndStreamRef channel);
Err SndStreamStart(SndStreamRef channel);
Err SndStreamStop(SndStreamRef channel);
Err SndStreamPause(SndStreamRef channel, Boolean pause);
Err SndStreamSetVolume(SndStreamRef channel, Int32 volume);
void SndPlaySystemSound(UInt8 beepID);

#ifdef __cplusplus
}
#endif

#endif
