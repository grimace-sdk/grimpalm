#include <stdlib.h>

#include "PalmOS.h"
#include "grimpalm/call.h"
#include "grimpalm/image.h"
#include "traps.h"

typedef struct sound_bridge {
    SndStreamBufferCallback callback;
    void *user_data;
    void *static_base;
    SndStreamRef channel;
    struct sound_bridge *next;
} sound_bridge;

Err __grimpalm_sound_trampoline(void *bridge, SndStreamRef channel, void *buffer, UInt32 frameCount);

static sound_bridge *bridges;

Err SndStreamCreate(SndStreamRef *channel, SndStreamMode mode, UInt32 sampleRate, SndSampleType type,
                    SndStreamWidth width, SndStreamBufferCallback callback, void *userData, UInt32 bufferFrames,
                    Boolean armNative) {
    sound_bridge *bridge = 0;
    void *function = (void *)callback;
    void *data = userData;
    if (armNative) {
        bridge = malloc(sizeof(sound_bridge));
        if (!bridge) {
            return 0x0800 | 2;
        }
        bridge->callback = callback;
        bridge->user_data = userData;
        bridge->static_base = __grimpalm_context.data_block;
        function = (void *)__grimpalm_sound_trampoline;
        data = bridge;
    }
    UInt8 reference[4] = {0};
    grimpalm_arguments arguments = {0};
    grimpalm_push_pointer(&arguments, reference);
    grimpalm_push8(&arguments, (UInt8)mode);
    grimpalm_push32(&arguments, sampleRate);
    grimpalm_push16(&arguments, (UInt16)type);
    grimpalm_push8(&arguments, (UInt8)width);
    grimpalm_push_pointer(&arguments, function);
    grimpalm_push_pointer(&arguments, data);
    grimpalm_push32(&arguments, bufferFrames);
    grimpalm_push8(&arguments, armNative);
    Err error = (Err)grimpalm_trap(sysTrapSndStreamCreate, &arguments);
    *channel = grimpalm_read32(reference);
    if (bridge) {
        if (error) {
            free(bridge);
        } else {
            bridge->channel = *channel;
            bridge->next = bridges;
            bridges = bridge;
        }
    }
    return error;
}

Err SndStreamDelete(SndStreamRef channel) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, channel);
    Err error = (Err)grimpalm_trap(sysTrapSndStreamDelete, &arguments);
    for (sound_bridge **link = &bridges; *link; link = &(*link)->next) {
        if ((*link)->channel == channel) {
            sound_bridge *bridge = *link;
            *link = bridge->next;
            free(bridge);
            break;
        }
    }
    return error;
}

Err SndStreamStart(SndStreamRef channel) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, channel);
    return (Err)grimpalm_trap(sysTrapSndStreamStart, &arguments);
}

Err SndStreamStop(SndStreamRef channel) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, channel);
    return (Err)grimpalm_trap(sysTrapSndStreamStop, &arguments);
}

Err SndStreamPause(SndStreamRef channel, Boolean pause) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, channel);
    grimpalm_push8(&arguments, pause);
    return (Err)grimpalm_trap(sysTrapSndStreamPause, &arguments);
}

Err SndStreamSetVolume(SndStreamRef channel, Int32 volume) {
    grimpalm_arguments arguments = {0};
    grimpalm_push32(&arguments, channel);
    grimpalm_push32(&arguments, (UInt32)volume);
    return (Err)grimpalm_trap(sysTrapSndStreamSetVolume, &arguments);
}

void SndPlaySystemSound(UInt8 beepID) {
    grimpalm_arguments arguments = {0};
    grimpalm_push8(&arguments, beepID);
    grimpalm_trap(sysTrapSndPlaySystemSound, &arguments);
}
