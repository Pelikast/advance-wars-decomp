/*
 * Save system setup: registers the callbacks and buffer used to build the save data, then detects
 * the save flash chip and scans its sectors.
 */

#include "save.h"

/* Sets the save callbacks and buffer, then detects the save flash chip and scans its sectors. */
void InitSaveSystem(s32 prepareMainSaveData, s32 initDefaultSaveData, s32 saveDataBuffer, s8 saveTimerNumber,
                    s32 saveTimerIntrPtr)
{
    gPrepareMainSaveData = (s32 (*)(s32))prepareMainSaveData;
    gInitDefaultSaveData = initDefaultSaveData;
    gSaveDataBuffer = saveDataBuffer;
    gSaveTimerNumber = saveTimerNumber;
    gSaveTimerIntrPtr = saveTimerIntrPtr;
    DetectSaveFlash();
    ScanSaveSectors(0);
}
