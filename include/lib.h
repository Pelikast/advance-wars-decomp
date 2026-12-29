#ifndef LIB_H
#define LIB_H

/* Nintendo's libraries: sound player (m4a) and flash memory. */

#include "constants.h"

struct MusicPlayerFade;
struct MusicPlayerTrack;
struct SongHeader;
struct WaveData;

/*
 * Main state of the sound engine (0xFB0 bytes): lock identifier, volume and mixing settings, callbacks, 12
 * sampled channels and the sample buffer sent to the two sound DMAs.
 */
struct SoundInfo
{
    /* 0x00 */ u32 ident; /* 0x68736D53 when ready, one more while the engine is in use (lock) */
    /* 0x04 */ u8 pcmDmaCounter; /* counter of the sound DMAs, compared with pcmDmaPeriod */
    /* 0x05 */ u8 reverb; /* 0 to 0x7F */
    /* 0x06 */ u8 maxChannels; /* sampled channels in use, 8 at the start, 12 at most; a count, never negative */
    /* 0x07 */ u8 masterVolume; /* 0 to 15, 15 at the start; never negative */
    /* 0x08 */ u8 sampleRateNumber; /* sample rate setting, entry number + 1 in gPcmSamplesPerVBlank */
    /* 0x09 */ u8 filler09[1];
    /* 0x0a */ u8 envelopeCounter; /* probably the frame counter that adds an extra envelope step to the Game Boy channels */
    /* 0x0b */ u8 pcmDmaPeriod; /* frames held by the sample buffer, 1584 / samplesPerVBlank */
    /* 0x0c */ u8 maxLines; /* limit in screen lines for the mixing, 0 = none */
    /* 0x0d */ u8 filler0D[3];
    /* 0x10 */ s32 samplesPerVBlank; /* samples mixed per frame */
    /* 0x14 */ s32 sampleRate; /* samples per second */
    /* 0x18 */ s32 sampleRateDivisor; /* 0x1000000 / sampleRate, halved and rounded; turns a frequency into a step in the sample */
    /* 0x1c */ void *cgbChannels; /* array of the 4 Game Boy channels */
    /* 0x20 */ void (*playerMainFunction)(); /* function run for the first music player of the chain, 0 = none */
    /* 0x24 */ void *firstMusicPlayer; /* last music player opened, head of the chain */
    /* 0x28 */ void (*cgbSound)(); /* updates the Game Boy channels */
    /* 0x2c */ void (*cgbOscOff)(); /* silences one Game Boy channel */
    /* 0x30 */ u32 (*midiKeyToCgbFreq)(); /* gives the Game Boy channel frequency of a note */
    /* 0x34 */ void *songCommandTable; /* gSongCommandTable, functions of the song commands */
    /* 0x38 */ void (*playNote)(); /* ply_note_rev01, starts a note */
    /* 0x3c */ void (*extVolPit)(); /* DummyFunc_rev at the start */
    /* 0x40 */ u8 filler40[0x10];
    /* 0x50 */ u8 channels[12][0x40]; /* the 12 sampled channels, 0x40 bytes each; the first byte is the status, 0 = silent */
    /* 0x350 */ s8 pcmBuffer[2][0x630]; /* mixed samples: 0 = right side (sound DMA 1), 1 = left side (sound DMA 2) */
};

/*
 * State of one music player of the sound engine (0x40 bytes): song being played, status, tempo, fade,
 * tracks and link to the next player; the 12-byte entries of gMusicPlayers hold a pointer to it.
 */
struct MusicPlayer
{
    /* 0x00 */ void *songHeader; /* song being played: track count, priority, instruments and track data */
    /* 0x04 */ u32 status; /* bit 31 = paused; 0 when a song starts */
    /* 0x08 */ u8 trackCount; /* at most 16 */
    /* 0x09 */ u8 priority; /* copied from the song header */
    /* 0x0a */ u8 filler0A[2];
    /* 0x0c */ u32 clock; /* probably the time since the start of the song, 0 when a song starts */
    /* 0x10 */ u8 filler10[8];
    /* 0x18 */ void *memoryArea; /* memory that the songs can read and write, gSongMemoryArea */
    /* 0x1c */ u16 baseTempo; /* tempo asked by the song, 150 when a song starts */
    /* 0x1e */ u16 tempoScale; /* 0x100 = normal speed */
    /* 0x20 */ u16 tempo; /* probably baseTempo after scaling, 150 when a song starts */
    /* 0x22 */ u16 tempoCounter; /* 0 when a song starts */
    /* 0x24 */ u16 fadeInterval; /* 0 = no fade */
    /* 0x26 */ u8 filler26[6];
    /* 0x2c */ void *tracks; /* array of tracks, 0x50 bytes each */
    /* 0x30 */ void *instruments; /* instrument table, copied from the song header */
    /* 0x34 */ u32 magic; /* 0x68736D53 when ready, one more while the player is being changed */
    /* 0x38 */ void (*nextPlayerFunction)(); /* function that runs the next player of the chain, 0 = none */
    /* 0x3c */ struct MusicPlayer *nextPlayer; /* next player of the chain, given to nextPlayerFunction */
};

/* One entry of the table of music players (0xC bytes): state of the player, its tracks and their number. */
struct MusicPlayerEntry
{
    /* 0x00 */ struct MusicPlayer *player; /* state of the music player */
    /* 0x04 */ void *tracks; /* array of tracks given to the player, 0x50 bytes each */
    /* 0x08 */ u8 trackCount; /* number of tracks in the array */
    /* 0x09 */ u8 filler09[3];
};

/*
 * Description of the save flash chip detected in the cartridge: sector layout, wait states and chip
 * identifier.
 */
struct FlashInfo
{
    /* 0x00 */ u8 filler00[4];
    /* 0x04 */ u32 sectorSize; /* bytes */
    /* 0x08 */ u8 sectorShift; /* address of a sector = 0x0E000000 + (sector number << sectorShift) */
    /* 0x09 */ u8 filler09[7];
    /* 0x10 */ u16 writeWaitState; /* low 2 bits of the wait state register 0x04000204 while erasing or programming */
    /* 0x12 */ u8 filler12[2];
    /* 0x14 */ u16 chipId; /* maker and device identifiers in one value */
};

/*
 * Driver table of one type of save flash memory: functions and chip size, then the sector size, sector
 * shift and wait states used to write it.
 */
struct FlashDriver
{
    /* 0x00 */ u8 filler00[0x18]; /* program, erase and polling functions, then chip size; not read through this table by the functions seen */
    /* 0x18 */ u32 sectorSize; /* bytes */
    /* 0x1c */ u8 sectorShift; /* sector number << sectorShift = offset of the sector in the flash memory */
    /* 0x1d */ u8 filler1D[7];
    /* 0x24 */ u16 waitStates; /* put in bits 0-1 of the wait control register (0x04000204) during flash access */
};

/*
 * One entry of the table of songs and sound effects (8 bytes): song data and the music player that plays
 * it.
 */
struct Song
{
    /* 0x00 */ void *header; /* song data */
    /* 0x04 */ u16 playerIndex; /* entry in the table of music players */
    /* 0x06 */ u8 filler06[2];
};

/*
 * One track of a music player of the sound engine (0x50 bytes): state flags and modulation (LFO) settings,
 * the only parts used by the C code.
 */
struct MusicTrack
{
    /* 0x00 */ u8 flags; /* 0x80 = track in use, 0x0C = pitch to recompute, 0x03 = volume to recompute */
    /* 0x01 */ u8 filler01[0x15];
    /* 0x16 */ u8 modulationValue; /* current value of the modulation, 0 when it is cleared */
    /* 0x17 */ u8 modulationDepth; /* 0 = no modulation */
    /* 0x18 */ u8 modulationType; /* 0 = acts on the pitch, other values = does not act on the pitch but on the volume or panning */
    /* 0x19 */ u8 lfoSpeed; /* speed of the modulation, 0 = no modulation */
    /* 0x1a */ u8 lfoCounter; /* progress of the modulation, 0 when it is cleared */
    /* 0x1b */ u8 filler1B[0x35]; /* not used by the C code; total size of 0x50 taken from the standard sound engine, to check against the step between tracks */
};

/*
 * One track of a music player (0x50 bytes, same object as struct MusicTrack), seen by the functions that
 * set its external volume and pitch.
 */
struct MusicTrackControl
{
    /* 0x00 */ u8 flags; /* 0x80 = track in use, 0x03 = volume to update, 0x0C = pitch to update */
    /* 0x01 */ u8 filler01[0xA];
    /* 0x0b */ s8 externalPitch; /* pitch shift asked by the game, semitones */
    /* 0x0c */ u8 filler0C[1];
    /* 0x0d */ u8 externalPitchFraction; /* fraction of a semitone, in 1/256 */
    /* 0x0e */ u8 filler0E[5];
    /* 0x13 */ u8 externalVolume; /* volume asked by the game divided by 4, 0x40 = normal */
    /* 0x14 */ u8 filler14[0x3C];
};

/* Frequency of a Game Boy sound channel, read whole or byte by byte */
union GameBoySoundFrequency
{
    u32 value;
    u8 bytes[4]; /* bytes[1] = high bits of the frequency, read alone when the control register is written */
};

struct GameBoySoundChannel
{
    /* 0x00 */ u8 flags; /* 0x80 = note to start, 0x40 = note to stop, 0x04 = echo, low 2 bits = phase of the envelope */
    /* 0x01 */ u8 channelType;
    /* 0x02 */ u8 rightVolume; /* read through a bit field */
    /* 0x03 */ u8 leftVolume; /* read through a bit field */
    /* 0x04 */ u8 attack; /* envelope setting */
    /* 0x05 */ u8 decay; /* envelope setting */
    /* 0x06 */ u8 sustain; /* envelope setting, in 1/16 of envelopePeak */
    /* 0x07 */ u8 release; /* envelope setting */
    /* 0x08 */ u8 filler08[1];
    /* 0x09 */ u8 envelopeVolume; /* current volume of the envelope */
    /* 0x0a */ u8 envelopePeak; /* volume reached at the end of the attack, computed from the two side volumes */
    /* 0x0b */ u8 envelopeCounter; /* time left before the next envelope step */
    /* 0x0c */ u8 echoVolume;
    /* 0x0d */ u8 echoLength;
    /* 0x0e */ u8 filler0E[0xB];
    /* 0x19 */ u8 sustainLevel; /* volume kept after the decay, computed from envelopePeak and sustain */
    /* 0x1a */ u8 frequencyControl; /* control bits written with the high bits of the frequency (registers NR14 to NR44) */
    /* 0x1b */ u8 panning; /* 0x0F = right, 0xF0 = left, 0xFF = both, limited by panningMask */
    /* 0x1c */ u8 panningMask; /* output bits of this channel */
    /* 0x1d */ u8 changeFlags; /* 1 = volume to update, 2 = frequency to update */
    /* 0x1e */ u8 soundLength;
    /* 0x1f */ u8 sweep; /* frequency sweep setting */
    /* 0x20 */ union GameBoySoundFrequency frequency;
    /* 0x24 */ void *waveData; /* wave pattern to play; the channels without a wave pattern keep their duty or noise setting here */
    /* 0x28 */ void *loadedWaveData; /* wave pattern already copied to the sound hardware */
    /* 0x2c */ u8 filler2C[0x14]; /* not used by these functions; one channel takes 0x40 bytes */
};

/* ---- variables ---- */

extern struct MusicPlayer gMusicPlayerSe4;
extern struct MusicPlayer gMusicPlayerBgm;
extern struct MusicPlayer gMusicPlayerSe3;
extern u16 (*gPollFlashStatus)(u8, u8 *, u8);
extern struct FlashInfo *gFlashInfo;
extern u16 gFlashBytesRemaining;

/* ---- functions ---- */

/* lib/m4a.c */
u32 MidiKey2fr(struct WaveData *wave, u8 key, u8 fineAdjust);
void DummyFunc(void);
void MPlayContinue(struct MusicPlayer *player);
void MPlayFadeOut(struct MusicPlayerFade *player, u16 speed);
void m4aSoundInit(void);
void m4aSoundMain(void);
void m4aSongNumStart(u16 songNum);
void m4aSongNumStartOrChange(u16 songNum);
void m4aSongNumStartOrContinue(u16 songNum);
void m4aSongNumStop(u16 songNum);
void m4aSongNumContinue(u16 songNum);
void m4aMPlayAllStop(void);
void m4aMPlayContinue(void);
void m4aMPlayAllContinue(void);
void m4aMPlayFadeOut(s32 player, u16 speed);
void m4aMPlayImmInit(struct MusicPlayer *mplayInfo);
void MPlayExtender(struct GameBoySoundChannel *cgbChans);

/* lib/m4a_engine.c */
void ClearChain_rev(s32 x);
void Clear64byte_rev(s32 address);
void SoundInit_rev01(struct SoundInfo *soundInfo);
void SampFreqSet_rev01(u32 mode);
void SoundMode_rev01(u32 mode);
void SoundClear_rev01(void);
void SoundVSyncOff_rev01(void);
void SoundVSyncOn_rev01(void);
void MPlayOpen_rev01(struct MusicPlayer *player, void *tracks, u32 trackCount);
void MPlayStart_rev01(struct MusicPlayer *player, struct SongHeader *header);
void MPlayStop_rev01(struct MusicPlayer *player);
void FadeOutBody_rev01(struct MusicPlayerFade *mplayInfo);
void TrkVolPitSet_rev01(s32 unused, struct MusicPlayerTrack *track);
u32 MidiKey2CgbFr(u8 channel, u8 key, u8 fineAdjust);
void CgbOscOff(u8 channel);
void CgbModVol(struct GameBoySoundChannel *channel);
void CgbSound(void);
void MPlayTempoControl(struct MusicPlayer *player, u16 tempoScale);
void MPlayVolumeControl(struct MusicPlayer *player, u16 trackBits, u16 volume);
void MPlayPitchControl(struct MusicPlayer *player, u16 trackBits, s16 pitch);
void MPlayPanpotControl(struct MusicPlayer *player, u16 trackBits, s8 pan);
void MP_clear_modM(struct MusicPlayerTrack *track);
void MPlayModDepthSet(struct MusicPlayer *player, u16 trackBits, u8 modDepth);
void MPlayLFOSpeedSet(struct MusicPlayer *player, u16 trackBits, u8 lfoSpeed);
void ply_memacc(struct MusicPlayer *mplayInfo, struct MusicPlayerTrack *track);
void ply_xcmd(struct MusicPlayer *player, struct MusicPlayerTrack *track);
void ply_xxx(s32 mplayInfo, s32 track);
void ply_xwave(s32 player, struct MusicPlayerTrack *track);
void ply_xtype(s32 player, struct MusicPlayerTrack *track);
void ply_xatta(s32 player, struct MusicPlayerTrack *track);
void ply_xdeca(s32 player, struct MusicPlayerTrack *track);
void ply_xsust(s32 player, struct MusicPlayerTrack *track);
void ply_xrele(s32 player, struct MusicPlayerTrack *track);
void ply_xiecv(s32 player, struct MusicPlayerTrack *track);
void ply_xiecl(s32 player, struct MusicPlayerTrack *track);
void ply_xleng(s32 player, struct MusicPlayerTrack *track);
void ply_xswee(s32 player, struct MusicPlayerTrack *track);
void DummyFunc_rev(void);

/* lib/agb_flash.c */
u16 ReadFlashID(void);
u16 IdentifyFlash_1M(void);
void FlashTimerIntr(void);
s32 SetFlashTimerIntr(u8 timer, u32 *handler);
void StartFlashTimer(u8 phase);
void StopFlashTimer(void);
u8 ReadFlash1(u8 *addr);
void SetReadFlash1(u16 *dest);
u16 PollingSR_512k_COMMON(u8 phase, u8 *addr, u8 lastData);
void ReadFlash_Core(u8 *src, u8 *dest, u32 size);
void ReadFlash(u16 sector, u32 offset, u8 *dest, u32 size);
u32 VerifyFlashSector_Core(u8 *expected, u8 *flash, u16 size);
s32 VerifyFlashSector(u16 sector, u8 *expected);

/* lib/agb_flash_le.c */
u16 EraseFlashChip_LE(void);
u16 EraseFlashSector_LE(u16 sector);
u16 ProgramFlashByte_LE(u8 *byteSource, u8 *flashDestination);
u16 ProgramFlashSector_LE(u16 sector, u8 *source);
u32 VerifyFlashCoreFF(u8 *addr);
u32 VerifyFlashErase(u8 *sectorAddr, u32 (*verifyErase)(u8 *));
u16 ProgramFlashSectorWithoutEraseCheck(u16 sector, u8 *source);

/* lib/agb_flash_at.c */
u16 EraseFlashChip_AT(void);
u16 EraseFlashSector_AT(u16 sector);
u16 EraseFlash4KB_AT(u16 sector);
u16 ProgramFlashSector_AT(u16 sector, u8 *source);
u16 ProgramFlash4KB_AT(u16 sector, u8 *source);

/* lib/string_memory.c */
u8 *CopyString_StringMemory(u8 *destination, const u8 *source);
s32 CompareStrings(u8 *firstString, u8 *second);
s32 GetStringLength(u8 *str);
s8 *FillMemory(s8 *destination, s32 fillByte, s32 count);
u8 *CopyMemory_StringMemory(u8 *destination, u8 *source, s32 count);

/* lib/float_math.c */
f32 CalcSinRadians(f32 x);
f32 CalcCosRadians(f32 x);
f32 GetAbsoluteFloat(f32 number);

/* lib/global_constructors.c */
void RunGlobalDestructors(void);
void RunGlobalConstructors(void);
void RunGlobalConstructorsOnce(void);

/* written in assembly, or part of the compiler library */
s32 DivRem(s32 number, s32 divisor);
void CpuSet(void *source, void *dest, u32 control);
void CpuFastSet(void *source, void *dest, u32 control);
s32 Div(s32 number, s32 divisor);
s32 LZ77UnCompWram(void *, s32);
s32 SoftReset(s32);
s32 LZ77UnCompVram(s32, s32);
s32 MultiBoot(void *);
s32 BgAffineSet(void *, void *, s32);
s32 RLUnCompVram(void *, s32);
s32 ApplyPaletteFades(void);
u32 umul3232H32(u32, u32);
s32 MPlyJmpTblCopy(void *);
void TrackStop_rev01(void *, void *);
s32 atexit(void *);

#endif /* LIB_H */
