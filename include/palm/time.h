#ifndef PALM_TIME_H
#define PALM_TIME_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct DateTimeType {
    Int16 second;
    Int16 minute;
    Int16 hour;
    Int16 day;
    Int16 month;
    Int16 year;
    Int16 weekDay;
} DateTimeType;

typedef DateTimeType *DateTimePtr;

UInt32 TimGetTicks(void);
UInt32 TimGetSeconds(void);
void TimSecondsToDateTime(UInt32 seconds, DateTimeType *dateTimeP);

#ifdef __cplusplus
}
#endif

#endif
