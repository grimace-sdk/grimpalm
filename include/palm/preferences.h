#ifndef PALM_PREFERENCES_H
#define PALM_PREFERENCES_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define noPreferenceFound -1

Int16 PrefGetAppPreferences(UInt32 creator, UInt16 id, void *prefs, UInt16 *prefsSize, Boolean saved);
void PrefSetAppPreferences(UInt32 creator, UInt16 id, Int16 version, const void *prefs, UInt16 prefsSize,
                           Boolean saved);

#ifdef __cplusplus
}
#endif

#endif
