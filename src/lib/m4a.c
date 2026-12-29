/*
 * Sound library: music players, song commands, Game Boy sound channels and the sampled
 * sound mixer of the game.
 */

#include "title.h"
#include "lib.h"

#define SOUND_ENGINE_MAGIC 0x68736D53

struct WaveData
{
    u16 type;
    u16 status;
    u32 freq;
    u32 loopStart;
    u32 size;
    s8 data[1];
};

struct ToneData
{
    u8 type;
    u8 key;
    u8 length;
    u8 pan_sweep;
    struct WaveData *wav;
    u8 attack;
    u8 decay;
    u8 sustain;
    u8 release;
};

struct SoundChannel;

/* Header of a song: the number of tracks, the priority, the instruments and the track data. */
struct SongHeader
{
    u8 trackCount;
    u8 blockCount;
    u8 priority;
    u8 reverb;
    struct ToneData *tone;
    u8 *part[1];
};

/* One track of a music player, 0x50 bytes. */
struct MusicPlayerTrack
{
    u8 flags;                  /* 0x00 */
    u8 wait;                   /* 0x01 */
    u8 patternLevel;           /* 0x02 */
    u8 repN;                   /* 0x03 */
    u8 gateTime;               /* 0x04 */
    u8 key;                    /* 0x05 */
    u8 velocity;               /* 0x06 */
    u8 runningStatus;          /* 0x07 */
    u8 keyM;                   /* 0x08 */
    u8 pitM;                   /* 0x09 */
    s8 keyShift;               /* 0x0a */
    s8 keyShiftX;              /* 0x0b */
    s8 tune;                   /* 0x0c */
    u8 pitX;                   /* 0x0d */
    s8 bend;                   /* 0x0e */
    u8 bendRange;              /* 0x0f */
    u8 volMR;                  /* 0x10 */
    u8 volML;                  /* 0x11 */
    u8 vol;                    /* 0x12 */
    u8 volX;                   /* 0x13 */
    s8 pan;                    /* 0x14 */
    s8 panX;                   /* 0x15 */
    s8 modulationValue;        /* 0x16 */
    u8 modulationDepth;        /* 0x17 */
    u8 modulationType;         /* 0x18 */
    u8 lfoSpeed;               /* 0x19 */
    u8 lfoCounter;             /* 0x1a */
    u8 lfoDelay;               /* 0x1b */
    u8 lfoDelayC;              /* 0x1c */
    u8 priority;               /* 0x1d */
    u8 echoVolume;             /* 0x1e */
    u8 echoLength;             /* 0x1f */
    struct SoundChannel *chan; /* 0x20 */
    struct ToneData tone;      /* 0x24 */
    u8 gap[10];                /* 0x30 */
    u16 unk_3A;                /* 0x3a */
    u32 unk_3C;                /* 0x3c */
    u8 *cmdPtr;                /* 0x40 */
    u8 *patternStack[3];       /* 0x44 */
};

/* Fade fields of a music player, not covered by the shared MusicPlayer structure. */
struct MusicPlayerFade
{
    u8 filler00[8];
    u8 trackCount;
    u8 filler09[0x1B];
    u16 fadeInterval;
    u16 fadeCounter;
    u16 fadeVolume;
    u8 filler2A[2];
    struct MusicPlayerTrack *tracks;
    u32 filler30;
    vu32 magic;
};

extern const u8 gKeyToFrequencyScale[];

extern const u32 gNoteFrequencies[];

extern const struct MusicPlayerEntry gMusicPlayers[];

extern const struct Song gSongs[];

extern u8 SoundMainRAM[];

extern u8 gSoundMainRamCode[];

extern struct SoundInfo gSoundInfo;

extern struct SoundInfo *gSoundInfoPtr;

extern struct GameBoySoundChannel gCgbChannels[];

extern void *gSongCommandTable[];

extern u8 ply_lfos_rev01[];

extern u8 ply_mod_rev01[];

extern u8 ply_endtie_rev01[];

/* Highest key and fine adjustment accepted by MidiKey2fr. */
#define MIDI_KEY_MAX 178

#define FINE_ADJUST_MAX 255

/* Bits of the status of a music player. */
#define MUSIC_PLAYER_PAUSED 0x80000000

/* Volume 0x100 is full. */
#define MUSIC_VOLUME_MAX 0x100

/* Entries of the song command table replaced by this sound engine. */
enum
{
    SONG_CMD_MEMACC = 8,
    SONG_CMD_LFOS = 17,
    SONG_CMD_MOD = 19,
    SONG_CMD_XCMD = 28,
    SONG_CMD_ENDTIE = 29,
    SONG_CMD_SAMPFREQ = 30,
    SONG_CMD_TRACKSTOP = 31,
    SONG_CMD_FADEOUT = 32,
    SONG_CMD_TRKVOLPITSET = 33
};

#define MIDI_KEY_MAX 178

#define FINE_ADJUST_MAX 255

/* Status bits of a music player and values kept in its state. */
#define MUSIC_PLAYER_PAUSED 0x80000000

#define MUSIC_VOLUME_MAX 0x100

/* Values shared by the music player and Game Boy channel routines. */
#define MUSIC_VOLUME_MAX 0x100

#define FINE_ADJUST_MAX 255

/* Operations of the ply_memacc song command. */
enum
{
    MEMACC_SET = 0,
    MEMACC_ADD = 1,
    MEMACC_SUB = 2,
    MEMACC_SET_FROM = 3,
    MEMACC_ADD_FROM = 4,
    MEMACC_SUB_FROM = 5,
    MEMACC_IF_EQ = 6,
    MEMACC_IF_NE = 7,
    MEMACC_IF_GT = 8,
    MEMACC_IF_GE = 9,
    MEMACC_IF_LE = 10,
    MEMACC_IF_LT = 11,
    MEMACC_IF_EQ_MEM = 12,
    MEMACC_IF_NE_MEM = 13,
    MEMACC_IF_GT_MEM = 14,
    MEMACC_IF_GE_MEM = 15,
    MEMACC_IF_LE_MEM = 16,
    MEMACC_IF_LT_MEM = 17
};

s32 SoundMain();

/* Converts a MIDI key and fine adjustment to the playback frequency of a sampled sound (wave). */
u32 MidiKey2fr(struct WaveData *wave, u8 key, u8 fineAdjust)
{
    u32 pitch;
    u32 nextPitch;
    u32 fraction = fineAdjust << 24;

    if (key > MIDI_KEY_MAX)
    {
        key = MIDI_KEY_MAX;
        fraction = FINE_ADJUST_MAX << 24;
    }

    pitch = gKeyToFrequencyScale[key];
    pitch = gNoteFrequencies[pitch & 0xF] >> (pitch >> 4);

    nextPitch = gKeyToFrequencyScale[key + 1];
    nextPitch = gNoteFrequencies[nextPitch & 0xF] >> (nextPitch >> 4);

    return umul3232H32(wave->freq, pitch + umul3232H32(nextPitch - pitch, fraction));
}

/* Empty function of the sound library. */
void DummyFunc(void)
{
}

/* Resumes a paused music player by clearing the pause bit of its status. */
void MPlayContinue(struct MusicPlayer *player)
{
    u32 magic = player->magic;

    if (magic == SOUND_ENGINE_MAGIC)
    {
        player->status &= ~MUSIC_PLAYER_PAUSED;
        player->magic = magic;
    }
}

/* Starts a fade-out on a music player; speed is the interval between volume steps. */
void MPlayFadeOut(struct MusicPlayerFade *player, u16 speed)
{
    u32 value = player->magic;

    if (value == SOUND_ENGINE_MAGIC)
    {
        value = speed << 16;
        player->fadeCounter = value >> 16;
        player->fadeInterval = speed;
        player->fadeVolume = MUSIC_VOLUME_MAX;
    }
}

/*
 * Initialises the sound engine: copies the mixer to RAM, sets the sound mode and opens every music
 * player.
 */
void m4aSoundInit(void)
{
    s32 i;
    s32 playerCount;

    CpuSet((void *)((s32)(SoundMainRAM + 1) & ~1), gSoundMainRamCode, 0x04000100);
    SoundInit_rev01(&gSoundInfo);
    MPlayExtender(gCgbChannels);
    SoundMode_rev01(0x0094FB00);
    playerCount = (u8 *)&gMusicPlayers - (u8 *)0x08143727;
    playerCount = (u16)playerCount;
    for (i = 0; i < (u16)playerCount; i++)
    {
        struct MusicPlayer *info;
        do
        {
            info = gMusicPlayers[i].player;
        } while (0);
        MPlayOpen_rev01(info, gMusicPlayers[i].tracks, gMusicPlayers[i].trackCount);
        info->memoryArea = &gSongMemoryArea;
    }
}

/* Runs the sound engine's main update. */
void m4aSoundMain(void)
{
    SoundMain();
}

/* Starts song number songNum on the music player assigned to it. */
void m4aSongNumStart(u16 songNum)
{
    const struct MusicPlayerEntry *players = gMusicPlayers;
    const struct Song *songs = gSongs;
    const struct Song *song = &songs[songNum];
    const struct MusicPlayerEntry *player = &players[song->playerIndex];

    MPlayStart_rev01(player->player, song->header);
}

/*
 * Starts a song unless it is already playing on its music player; a finished or paused song is
 * restarted.
 */
void m4aSongNumStartOrChange(u16 songNum)
{
    const struct MusicPlayerEntry *players = gMusicPlayers;
    const struct Song *songs = gSongs;
    const struct Song *song = &songs[songNum];
    const struct MusicPlayerEntry *player = &players[song->playerIndex];

    if (player->player->songHeader != song->header)
    {
        MPlayStart_rev01(player->player, song->header);
    }
    else if ((player->player->status & 0xFFFF) == 0 || (player->player->status & 0x80000000))
    {
        MPlayStart_rev01(player->player, song->header);
    }
}

/* Starts a song if it is not the current one or has ended, or resumes it if it is paused. */
void m4aSongNumStartOrContinue(u16 songNum)
{
    const struct MusicPlayerEntry *mplayTable = gMusicPlayers;
    const struct Song *songTable = gSongs;
    const struct Song *song = &songTable[songNum];
    const struct MusicPlayerEntry *mplay = &mplayTable[song->playerIndex];

    if (mplay->player->songHeader != song->header)
        MPlayStart_rev01(mplay->player, song->header);
    else if ((mplay->player->status & 0xFFFF) == 0)
        MPlayStart_rev01(mplay->player, song->header);
    else if (mplay->player->status & 0x80000000)
        MPlayContinue(mplay->player);
}

/* Stops a song if it is the current one on its music player. */
void m4aSongNumStop(u16 songNum)
{
    const struct MusicPlayerEntry *playerTable = gMusicPlayers;
    const struct Song *songTable = gSongs;
    const struct Song *song = &songTable[songNum];
    const struct MusicPlayerEntry *player = &playerTable[song->playerIndex];

    if (player->player->songHeader == song->header)
        MPlayStop_rev01(player->player);
}

/* Resumes a song if it is the current one on its music player. */
void m4aSongNumContinue(u16 songNum)
{
    const struct MusicPlayerEntry *playerTable = gMusicPlayers;
    const struct Song *songTable = gSongs;
    const struct Song *song = &songTable[songNum];
    const struct MusicPlayerEntry *player = &playerTable[song->playerIndex];

    if (player->player->songHeader == song->header)
        MPlayContinue(player->player);
}

/* Stops all music players. */
void m4aMPlayAllStop(void)
{
    u16 count;
    s32 remaining;
    const struct MusicPlayerEntry *player;

    count = (u16)((u8 *)&gMusicPlayers - (u8 *)0x08143727);
    if (count != 0)
    {
        player = (const struct MusicPlayerEntry *)0x08143730;
        remaining = count;
        do
        {
            MPlayStop_rev01(player->player);
            player++;
            remaining--;
        } while (remaining != 0);
    }
}

/* Resumes one paused music player. */
void m4aMPlayContinue(void)
{
    ((s32 (*)())MPlayContinue)();
}

/* Resumes all music players. */
void m4aMPlayAllContinue(void)
{
    s32 i;

    for (i = 0; i < (u16)((u8 *)&gMusicPlayers - (u8 *)0x08143727); i++)
        MPlayContinue(((const struct MusicPlayerEntry *)0x08143730)[i].player);
}

/* Starts a fade-out on music player player with step interval speed. */
void m4aMPlayFadeOut(s32 player, u16 speed)
{
    MPlayFadeOut((struct MusicPlayerFade *)player, speed);
}

/* Immediately resets to default values those tracks of a music player that are waiting to be initialised. */
void m4aMPlayImmInit(struct MusicPlayer *mplayInfo)
{
    s32 trackCount = mplayInfo->trackCount;
    struct MusicPlayerTrack *track = mplayInfo->tracks;

    while (trackCount > 0)
    {
        if (0x80 & track->flags)
        {
            if (0x40 & track->flags)
            {
                Clear64byte_rev((s32)track);
                track->flags = 0x80;
                track->bendRange = 2;
                track->volX = 0x40;
                track->lfoSpeed = 0x16;
                track->tone.type = 1;
            }
        }
        trackCount--;
        track++;
    }
}

/*
 * Adds Game Boy channel support and extra song commands to the sound engine; cgbChans is the array
 * of 4 channels.
 */
void MPlayExtender(struct GameBoySoundChannel *cgbChans)
{
    struct SoundInfo *soundInfo;
    u32 ident;
    u32 zero;
    float maxLines;

    *(vu16 *)0x04000084 = 0x8F;
    *(vu16 *)0x04000080 = 0x77;
    *(vu8 *)0x04000063 = 8;
    *(vu8 *)0x04000069 = 8;
    *(vu8 *)0x04000079 = 8;
    *(vu8 *)0x04000065 = 0x80;
    *(vu8 *)0x0400006D = 0x80;
    *(vu8 *)0x0400007D = 0x80;
    *(vu8 *)0x04000070 = 0;
    *(vu16 *)0x04000080 = 0xFF77;

    soundInfo = gSoundInfoPtr;
    ident = soundInfo->ident;
    if (ident != SOUND_ENGINE_MAGIC)
        return;
    soundInfo->ident = ident + 1;

    gSongCommandTable[8] = (void *)((u8 *)ply_memacc + 1);
    gSongCommandTable[17] = ply_lfos_rev01 + 1;
    gSongCommandTable[19] = ply_mod_rev01 + 1;
    gSongCommandTable[28] = (void *)((u8 *)ply_xcmd + 1);
    gSongCommandTable[29] = ply_endtie_rev01 + 1;
    gSongCommandTable[30] = (void *)((u8 *)SampFreqSet_rev01 + 1);
    gSongCommandTable[31] = (void *)((u8 *)TrackStop_rev01 + 1);
    gSongCommandTable[32] = (void *)((u8 *)FadeOutBody_rev01 + 1);
    gSongCommandTable[33] = (void *)((u8 *)TrkVolPitSet_rev01 + 1);

    soundInfo->cgbChannels = cgbChans;
    soundInfo->cgbSound = (void (*)())((u8 *)CgbSound + 1);
    soundInfo->cgbOscOff = (void (*)())((u8 *)CgbOscOff + 1);
    soundInfo->midiKeyToCgbFreq = (u32 (*)())((u8 *)MidiKey2CgbFr + 1);
    maxLines = 0.0f;
    soundInfo->maxLines = *(u8 *)&maxLines;

    zero = 0;
    CpuSet(&zero, cgbChans, 0x05000040);

    cgbChans[0].channelType = 1;
    cgbChans[0].panningMask = 0x11;
    cgbChans[1].channelType = 2;
    cgbChans[1].panningMask = 0x22;
    cgbChans[2].channelType = 3;
    cgbChans[2].panningMask = 0x44;
    cgbChans[3].channelType = 4;
    cgbChans[3].panningMask = 0x88;

    soundInfo->ident = ident;
}
