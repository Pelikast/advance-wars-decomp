/*
 * Nintendo's sound player, second part: sound hardware set-up, music players, fades, volume and pitch,
 * Game Boy channels and the commands of the music data.
 */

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

extern const u8 gCgbKeyScales[];

extern const s16 gCgbNoteFrequencies[];

extern const u8 gCgbNoiseFrequencies[];

extern struct SoundInfo *gSoundInfoPtr;

extern void *gSongCommandTable[];

extern const u16 gPcmSamplesPerVBlank[];

extern u8 MPlayMain_rev01;

extern u8 ply_note_rev01[];

extern s32 (*gClearChainFunc)(s32);

extern void (*gClear64byteFunc)(s32);

extern const u8 gCgbWaveVolumes[];

typedef void (*XcmdFunc)(void *, struct MusicPlayerTrack *);

extern XcmdFunc gExtendedSongCommands[];

extern void (*gSongCommandGoto)(struct MusicPlayer *, struct MusicPlayerTrack *);

#define FINE_ADJUST_MAX 255

/* Bits of the status of a music player. */
#define MUSIC_PLAYER_PAUSED 0x80000000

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

#define FINE_ADJUST_MAX 255

/* Status bits of a music player and values kept in its state. */
#define MUSIC_PLAYER_PAUSED 0x80000000

/* Flags of the flags byte of a music player track. */
#define MUSIC_TRACK_FLAG_VOLUME 0x01

#define MUSIC_TRACK_FLAG_PITCH 0x04

#define MUSIC_TRACK_FLAG_IN_USE 0x80

/* Volume step of a fade-out and panning limits. */
#define FADE_VOLUME_STEP 16

#define CGB_PANNING_RIGHT 0x0F

#define CGB_PANNING_LEFT 0xF0

#define CGB_PANNING_BOTH 0xFF

#define CGB_PANNING_MIN -128

#define CGB_PANNING_CENTER 128

#define CGB_PANNING_MAX 127

#define CGB_VOLUME_MAX 15

/* Game Boy channel used for noise, and key ranges of the frequency conversion. */
#define CGB_NOISE_CHANNEL 4

#define CGB_NOISE_KEY_OFFSET 21

#define CGB_NOISE_KEY_MAX 59

#define CGB_KEY_OFFSET 36

#define CGB_KEY_MAX 130

#define CGB_FREQUENCY_BIAS 2048

#define MUSIC_TRACK_FLAG_IN_USE 0x80

/* Volume step of a fade-out. */
#define FADE_VOLUME_STEP 16

/* Key ranges of the Game Boy frequency conversion (channel 4 is the noise channel). */
#define CGB_NOISE_CHANNEL 4

#define CGB_NOISE_KEY_LOW 20

#define CGB_NOISE_KEY_OFFSET 21

#define CGB_NOISE_KEY_MAX 59

#define CGB_KEY_LOW 35

#define CGB_KEY_OFFSET 36

#define CGB_KEY_MAX 130

#define FINE_ADJUST_MAX 255

#define CGB_FREQUENCY_BIAS 2048

/* Panning of a Game Boy channel and maximum envelope volume. */
#define CGB_PANNING_RIGHT 0x0F

#define CGB_PANNING_LEFT 0xF0

#define CGB_PANNING_BOTH 0xFF

#define CGB_VOLUME_MAX 15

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

/* Flags of a track asking for its volume or its pitch to be recomputed. */
#define MUSIC_TRACK_RECOMPUTE_VOLUME 0x03

#define MUSIC_TRACK_RECOMPUTE_PITCH 0x0C

/*
 * Calls, through the song command table in RAM, the library routine that unlinks a sound channel
 * from its track.
 */
void ClearChain_rev(s32 x)
{
    return gClearChainFunc(x);
}

/*
 * Calls, through the song command table in RAM, the library routine that clears 64 bytes at the
 * given address.
 */
void Clear64byte_rev(s32 address)
{
    gClear64byteFunc(address);
}

/*
 * Initialises the sound hardware, the two sound DMAs and the sound engine state given in
 * soundInfo.
 */
void SoundInit_rev01(struct SoundInfo *soundInfo)
{
    s32 zero;
    void *dummy;

    soundInfo->ident = 0;
    if (*(vu32 *)0x040000C4 & 0x02000000)
        *(vu32 *)0x040000C4 = 0x84400004;
    if (*(vu32 *)0x040000D0 & 0x02000000)
        *(vu32 *)0x040000D0 = 0x84400004;
    *(vu16 *)0x040000C6 = 0x400;
    *(vu16 *)0x040000D2 = 0x400;
    *(vu16 *)0x04000084 = 0x8F;
    *(vu16 *)0x04000082 = 0xA90E;
    *(vu8 *)0x04000089 = (0x3F & *(vu8 *)0x04000089) | 0x40;
    *(void **)0x040000BC = (void *)((u8 *)soundInfo + 0x350);
    *(vu32 *)0x040000C0 = 0x040000A0;
    *(void **)0x040000C8 = (void *)((u8 *)soundInfo + 0x980);
    *(vu32 *)0x040000CC = 0x040000A4;
    gSoundInfoPtr = soundInfo;
    zero = 0;
    CpuSet(&zero, soundInfo, 0x050003EC);
    soundInfo->maxChannels = 8;
    soundInfo->masterVolume = 0xF;
    soundInfo->playNote = (void (*)())(ply_note_rev01 + 1);
    dummy = (void *)((u8 *)DummyFunc_rev + 1);
    soundInfo->cgbSound = (void (*)())dummy;
    soundInfo->cgbOscOff = (void (*)())dummy;
    soundInfo->midiKeyToCgbFreq = (u32 (*)())dummy;
    soundInfo->extVolPit = (void (*)())dummy;
    MPlyJmpTblCopy(&gSongCommandTable);
    soundInfo->songCommandTable = &gSongCommandTable;
    SampFreqSet_rev01(0x40000);
    soundInfo->ident = SOUND_ENGINE_MAGIC;
}

/*
 * Sets the mixing sample rate from bits 16-19 of mode and restarts the sound timer in step with
 * the screen.
 */
void SampFreqSet_rev01(u32 mode)
{
    struct SoundInfo *soundInfo = gSoundInfoPtr;

    mode = (mode & 0xF0000) >> 16;
    soundInfo->sampleRateNumber = mode;
    soundInfo->samplesPerVBlank = gPcmSamplesPerVBlank[mode - 1];
    soundInfo->pcmDmaPeriod = 1584 / soundInfo->samplesPerVBlank;
    soundInfo->sampleRate = (597275 * soundInfo->samplesPerVBlank + 5000) / 10000;
    soundInfo->sampleRateDivisor = (0x1000000 / soundInfo->sampleRate + 1) >> 1;

    *(vu16 *)0x04000102 = 0;
    *(vu16 *)0x04000100 = -(0x44940 / soundInfo->samplesPerVBlank);

    SoundVSyncOn_rev01();

    while (*(vu8 *)0x04000006 == 159)
        ;
    while (*(vu8 *)0x04000006 != 159)
        ;

    *(vu16 *)0x04000102 = 0x80;
}

/*
 * Changes reverb, channel count, master volume, output resolution and sample rate from the bit
 * fields of mode; empty fields are left unchanged.
 */
void SoundMode_rev01(u32 mode)
{
    struct SoundInfo *soundInfo = gSoundInfoPtr;
    u32 field;

    if (soundInfo->ident != SOUND_ENGINE_MAGIC)
        return;
    soundInfo->ident++;

    field = mode & 0xFF;
    if (field)
        soundInfo->reverb = field & 0x7F;

    field = mode & 0xF00;
    if (field)
    {
        u8 *chan;

        soundInfo->maxChannels = field >> 8;
        field = 12;
        chan = &soundInfo->channels[0][0];
        while (field != 0)
        {
            *chan = 0;
            field--;
            chan += 0x40;
        }
    }

    field = mode & 0xF000;
    if (field)
        soundInfo->masterVolume = field >> 12;

    field = mode & 0xB00000;
    if (field)
    {
        field = (field & 0x300000) >> 14;
        *(vu8 *)0x04000089 = (*(vu8 *)0x04000089 & 0x3F) | field;
    }

    field = mode & 0xF0000;
    if (field)
    {
        SoundVSyncOff_rev01();
        SampFreqSet_rev01(field);
    }

    soundInfo->ident = SOUND_ENGINE_MAGIC;
}

/* Silences all sampled and Game Boy sound channels at once. */
void SoundClear_rev01(void)
{
    struct SoundInfo *soundInfo = gSoundInfoPtr;
    u8 *chan;
    s32 i;

    if (soundInfo->ident != SOUND_ENGINE_MAGIC)
        return;

    soundInfo->ident++;

    i = 12;
    chan = &soundInfo->channels[0][0];
    while (i > 0)
    {
        chan[0] = 0;
        i--;
        chan += 0x40;
    }

    chan = soundInfo->cgbChannels;
    if (chan != NULL)
    {
        for (i = 1; i <= 4; i++, chan += 0x40)
        {
            ((void (*)(u8))soundInfo->cgbOscOff)(i);
            chan[0] = 0;
        }
    }

    soundInfo->ident = SOUND_ENGINE_MAGIC;
}

/* Suspends the sound engine: locks it, stops the two sound DMAs and clears the sample buffer. */
void SoundVSyncOff_rev01(void)
{
    struct SoundInfo *soundInfo = gSoundInfoPtr;
    u32 zero;

    if (soundInfo->ident >= SOUND_ENGINE_MAGIC && soundInfo->ident <= SOUND_ENGINE_MAGIC + 1)
    {
        soundInfo->ident += 10;

        if (*(vu32 *)0x040000C4 & 0x02000000)
            *(vu32 *)0x040000C4 = 0x84400004;
        if (*(vu32 *)0x040000D0 & 0x02000000)
            *(vu32 *)0x040000D0 = 0x84400004;

        *(vu16 *)0x040000C6 = 0x400;
        *(vu16 *)0x040000D2 = 0x400;

        zero = 0;
        CpuSet(&zero, soundInfo->pcmBuffer, 0x05000000 | (sizeof(soundInfo->pcmBuffer) / 4));
    }
}

/*
 * Restarts the two sound DMAs and unlocks the sound engine after it was suspended (Nintendo sound
 * library name kept).
 */
void SoundVSyncOn_rev01(void)
{
    struct SoundInfo *soundInfo = gSoundInfoPtr;
    u32 ident = soundInfo->ident;

    if (ident != SOUND_ENGINE_MAGIC)
    {
        /* restart both sound DMAs: enable, 32-bit, repeat, FIFO timing */
        *(vu16 *)0x040000C6 = 0xB600;
        *(vu16 *)0x040000D2 = 0xB600;
        *(vu8 *)&soundInfo->pcmDmaCounter &= 0;
        soundInfo->ident = ident - 10;
    }
}

/*
 * Initialises a music player with its track array and track count (at most 16), and links it into
 * the sound engine's player chain.
 */
void MPlayOpen_rev01(struct MusicPlayer *player, void *tracks, u32 trackCount)
{
    struct SoundInfo *soundInfo;
    struct MusicPlayerTrack *track;
    u32 ident;
    u8 count;
    void (*nextFunction)();

    track = tracks;
    count = trackCount;
    if (count != 0)
    {
        if ((u32)count > 0x10)
            count = 0x10;
        soundInfo = gSoundInfoPtr;
        ident = soundInfo->ident;
        if (ident == SOUND_ENGINE_MAGIC)
        {
            soundInfo->ident = ident + 1;
            Clear64byte_rev((s32)player);
            player->tracks = track;
            player->trackCount = count;
            player->status = 0x80000000;
            if (count != 0)
            {
                do
                {
                    track->flags = 0;
                    count -= 1;
                    track++;
                } while (count != 0);
            }
            nextFunction = soundInfo->playerMainFunction;
            if (nextFunction != NULL)
            {
                player->nextPlayerFunction = nextFunction;
                player->nextPlayer = soundInfo->firstMusicPlayer;
                soundInfo->playerMainFunction = NULL;
            }
            soundInfo->firstMusicPlayer = player;
            soundInfo->playerMainFunction = (void (*)())(&MPlayMain_rev01 + 1);
            soundInfo->ident = SOUND_ENGINE_MAGIC;
            player->magic = SOUND_ENGINE_MAGIC;
        }
    }
}

/*
 * Starts a song on a music player: resets tempo and fade, assigns each track its data and stops
 * the unused tracks.
 */
void MPlayStart_rev01(struct MusicPlayer *player, struct SongHeader *header)
{
    s32 i;
    struct MusicPlayerTrack *track;

    if (player->magic == SOUND_ENGINE_MAGIC)
    {
        player->magic++;
        player->status = 0;
        player->songHeader = header;
        player->instruments = header->tone;
        player->priority = header->priority;
        player->clock = 0;
        player->baseTempo = 150;
        player->tempo = 150;
        player->tempoScale = 0x100;
        player->tempoCounter = 0;
        player->fadeInterval = 0;
        i = 0;
        track = player->tracks;
        while (i < (s32)header->trackCount && i < (s32)player->trackCount)
        {
            TrackStop_rev01(player, track);
            track->flags = 0xC0;
            track->chan = 0;
            track->cmdPtr = header->part[i];
            i++;
            track++;
        }
        while (i < (s32)player->trackCount)
        {
            TrackStop_rev01(player, track);
            track->flags = 0;
            i++;
            track++;
        }
        if (0x80 & header->reverb)
        {
            SoundMode_rev01(header->reverb);
        }
        player->magic = SOUND_ENGINE_MAGIC;
    }
}

/* Pauses a music player and silences all its tracks. */
void MPlayStop_rev01(struct MusicPlayer *player)
{
    u32 ident = player->magic;
    s32 count;
    struct MusicPlayerTrack *track;

    if (ident == SOUND_ENGINE_MAGIC)
    {
        player->magic = ident + 1;
        player->status |= MUSIC_PLAYER_PAUSED;
        count = player->trackCount;
        track = player->tracks;
        if (count > 0)
        {
            do
            {
                TrackStop_rev01(player, track);
                count -= 1;
                track++;
            } while (count > 0);
        }
        player->magic = SOUND_ENGINE_MAGIC;
    }
}

/*
 * Advances a music player's fade-out: lowers the volume of its tracks at each fade interval, then
 * stops them when it reaches zero.
 */
void FadeOutBody_rev01(struct MusicPlayerFade *mplayInfo)
{
    s32 trackCount;
    struct MusicPlayerTrack *track;

    if (mplayInfo->fadeInterval == 0)
        return;
    if (--mplayInfo->fadeCounter != 0)
        return;

    if ((s16)(mplayInfo->fadeVolume -= FADE_VOLUME_STEP) <= 0)
    {
        trackCount = mplayInfo->trackCount;
        track = mplayInfo->tracks;
        while (trackCount > 0)
        {
            TrackStop_rev01(mplayInfo, track);
            track->flags = 0;
            trackCount--;
            track++;
        }
    }
    else
    {
        mplayInfo->fadeCounter = mplayInfo->fadeInterval;
        trackCount = mplayInfo->trackCount;
        track = mplayInfo->tracks;
        while (trackCount > 0)
        {
            if (MUSIC_TRACK_FLAG_IN_USE & track->flags)
            {
                track->volX = mplayInfo->fadeVolume >> 2;
                track->flags |= 3;
            }
            trackCount--;
            track++;
        }
    }
}

/*
 * Recomputes a track's left and right volumes and its pitch from volume, pan, bend, tuning, key
 * shift and modulation when flagged as changed.
 */
void TrkVolPitSet_rev01(s32 unused, struct MusicPlayerTrack *track)
{
    if (track->flags & MUSIC_TRACK_FLAG_VOLUME)
    {
        s32 pan;
        u32 volume;

        volume = (u32)(track->vol * track->volX) >> 5;
        if (track->modulationType == 1)
            volume = (u32)(volume * (track->modulationValue + CGB_PANNING_CENTER)) >> 7;

        pan = track->pan * 2 + track->panX;
        if (track->modulationType == 2)
            pan += track->modulationValue;

        if (pan < CGB_PANNING_MIN)
            pan = CGB_PANNING_MIN;
        else if (pan > CGB_PANNING_MAX)
            pan = CGB_PANNING_MAX;

        track->volMR = (u32)(volume * (pan + CGB_PANNING_CENTER)) >> 8;
        track->volML = (u32)(volume * (CGB_PANNING_MAX - pan)) >> 8;
    }

    if (track->flags & MUSIC_TRACK_FLAG_PITCH)
    {
        s32 pitch;
        s32 bend;

        bend = track->bend * track->bendRange;
        pitch = (track->tune + bend) * 4 + (track->keyShift << 8) + (track->keyShiftX << 8) + track->pitX;
        if (track->modulationType == 0)
            pitch += track->modulationValue << 4;

        track->keyM = pitch >> 8;
        track->pitM = pitch;
    }

    track->flags &= ~(MUSIC_TRACK_FLAG_VOLUME | MUSIC_TRACK_FLAG_PITCH);
}

/*
 * Converts a MIDI key and fine adjustment to the frequency register value of a Game Boy sound
 * channel (4 = noise).
 */
u32 MidiKey2CgbFr(u8 channel, u8 key, u8 fineAdjust)
{
    s32 freq;
    s32 nextFreq;

    if (channel == CGB_NOISE_CHANNEL)
    {
        if (key <= CGB_NOISE_KEY_LOW)
        {
            key = 0;
        }
        else
        {
            key -= CGB_NOISE_KEY_OFFSET;
            if (key > CGB_NOISE_KEY_MAX)
                key = CGB_NOISE_KEY_MAX;
        }
        return gCgbNoiseFrequencies[key];
    }

    if (key <= CGB_KEY_LOW)
    {
        fineAdjust = 0;
        key = 0;
    }
    else
    {
        key -= CGB_KEY_OFFSET;
        if (key > CGB_KEY_MAX)
        {
            key = CGB_KEY_MAX;
            fineAdjust = FINE_ADJUST_MAX;
        }
    }

    freq = gCgbKeyScales[key];
    freq = gCgbNoteFrequencies[freq & 0xF] >> (freq >> 4);
    nextFreq = gCgbKeyScales[key + 1];
    nextFreq = gCgbNoteFrequencies[nextFreq & 0xF] >> (nextFreq >> 4);
    return freq + ((fineAdjust * (nextFreq - freq)) >> 8) + CGB_FREQUENCY_BIAS;
}

/* Silences one Game Boy sound channel (1 to 4) through its hardware registers. */
void CgbOscOff(u8 channel)
{
    switch (channel)
    {
    case 1:
        *(vu8 *)0x04000063 = 8;
        *(vu8 *)0x04000065 = 0x80;
        break;
    case 2:
        *(vu8 *)0x04000069 = 8;
        *(vu8 *)0x0400006D = 0x80;
        break;
    case 3:
        *(vu8 *)0x04000070 = 0;
        break;
    default:
        *(vu8 *)0x04000079 = 8;
        *(vu8 *)0x0400007D = 0x80;
        break;
    }
}

/*
 * Computes a Game Boy sound channel's panning, envelope peak and sustain level from its two side
 * volumes.
 */
void CgbModVol(struct GameBoySoundChannel *channel)
{
    u32 volume;

    if (channel->rightVolume >= channel->leftVolume)
    {
        if ((channel->rightVolume >> 1) < channel->leftVolume)
            goto bothSides;
        channel->panning = CGB_PANNING_RIGHT;
        goto envelopePeak;
    }
    else
    {
        if ((channel->leftVolume >> 1) < channel->rightVolume)
            goto bothSides;
        channel->panning = CGB_PANNING_LEFT;
        goto envelopePeak;
    }
bothSides:
    channel->panning = CGB_PANNING_BOTH;
    volume = ((u32)channel->rightVolume + (u32)channel->leftVolume) >> 4;
    channel->envelopePeak = volume;
    goto sustainLevel;
envelopePeak:
    volume = ((u32)channel->rightVolume + (u32)channel->leftVolume) >> 4;
    channel->envelopePeak = volume;
    if (volume > CGB_VOLUME_MAX)
        channel->envelopePeak = CGB_VOLUME_MAX;
sustainLevel:
    channel->sustainLevel = (channel->envelopePeak * channel->sustain + CGB_VOLUME_MAX) >> 4;
    channel->panning = channel->panning & channel->panningMask;
}

/*
 * Updates the four Game Boy sound channels: note start and stop, envelope, echo, frequency and
 * panning registers.
 */
void CgbSound(void)
{
    s32 ch;
    struct GameBoySoundChannel *channels;
    s32 prevC15;
    struct SoundInfo *soundInfo = gSoundInfoPtr;
    vu8 *nrx0ptr;
    vu8 *nrx1ptr;
    vu8 *nrx2ptr;
    vu8 *nrx3ptr;
    vu8 *nrx4ptr;
    u8 evAdd;
    int mask = 0xff;

    if (soundInfo->envelopeCounter)
        soundInfo->envelopeCounter--;
    else
        soundInfo->envelopeCounter = 14;
    for (ch = 1, channels = soundInfo->cgbChannels; ch <= 4; ch++, channels++)
    {
        if (!(channels->flags & 0xc7))
            continue;
        switch (ch)
        {
        case 1:
            nrx0ptr = (vu8 *)((0x4000000 + 0x60));
            nrx1ptr = (vu8 *)((0x4000000 + 0x62));
            nrx2ptr = (vu8 *)((0x4000000 + 0x63));
            nrx3ptr = (vu8 *)((0x4000000 + 0x64));
            nrx4ptr = (vu8 *)((0x4000000 + 0x65));
            break;
        case 2:
            nrx0ptr = (vu8 *)((0x4000000 + 0x60) + 1);
            nrx1ptr = (vu8 *)((0x4000000 + 0x68));
            nrx2ptr = (vu8 *)((0x4000000 + 0x69));
            nrx3ptr = (vu8 *)((0x4000000 + 0x6c));
            nrx4ptr = (vu8 *)((0x4000000 + 0x6d));
            break;
        case 3:
            nrx0ptr = (vu8 *)((0x4000000 + 0x70));
            nrx1ptr = (vu8 *)((0x4000000 + 0x72));
            nrx2ptr = (vu8 *)((0x4000000 + 0x73));
            nrx3ptr = (vu8 *)((0x4000000 + 0x74));
            nrx4ptr = (vu8 *)((0x4000000 + 0x75));
            break;
        default:
            nrx0ptr = (vu8 *)((0x4000000 + 0x70) + 1);
            nrx1ptr = (vu8 *)((0x4000000 + 0x78));
            nrx2ptr = (vu8 *)((0x4000000 + 0x79));
            nrx3ptr = (vu8 *)((0x4000000 + 0x7c));
            nrx4ptr = (vu8 *)((0x4000000 + 0x7d));
            break;
        }
        prevC15 = soundInfo->envelopeCounter;
        if (channels->flags & 0x80)
        {
            if (!(channels->flags & 0x40))
            {
                channels->flags = 3;
                channels->changeFlags = 3;
                CgbModVol(channels);
                switch (ch)
                {
                case 1:
                    *nrx0ptr = channels->sweep;
                case 2:
                    *nrx1ptr = ((u32)channels->waveData << 6) + channels->soundLength;
                    goto loc_82E0E30;
                case 3:
                    if (channels->waveData != channels->loadedWaveData)
                    {
                        *nrx0ptr = 0x40;
                        (*(vu32 *)(0x4000000 + 0x90)) = ((u32 *)channels->waveData)[0];
                        (*(vu32 *)(0x4000000 + 0x94)) = ((u32 *)channels->waveData)[1];
                        (*(vu32 *)(0x4000000 + 0x98)) = ((u32 *)channels->waveData)[2];
                        (*(vu32 *)(0x4000000 + 0x9c)) = ((u32 *)channels->waveData)[3];
                        channels->loadedWaveData = channels->waveData;
                    }
                    *nrx0ptr = 0;
                    *nrx1ptr = channels->soundLength;
                    if (channels->soundLength)
                        channels->frequencyControl = 0xC0;
                    else
                        channels->frequencyControl = 0x80;
                    break;
                default:
                    *nrx1ptr = channels->soundLength;
                    *nrx3ptr = (u32)channels->waveData << 3;
loc_82E0E30:
                    evAdd = channels->attack + 8;
                    if (channels->soundLength)
                        channels->frequencyControl = 64;
                    else
                        channels->frequencyControl = 0;
                    break;
                }
                channels->envelopeCounter = channels->attack;
                if ((s8)(channels->attack & mask))
                {
                    channels->envelopeVolume = 0;
                    goto EC_MINUS;
                }
                else
                {
                    goto loc_82E0F96;
                }
            }
            else
            {
                goto loc_82E0E82;
            }
        }
        else if (channels->flags & 0x04)
        {
            channels->echoLength--;
            if ((s8)(channels->echoLength & mask) <= 0)
            {
loc_82E0E82:
                CgbOscOff(ch);
                channels->flags = 0;
                goto LAST_LABEL;
            }
            goto loc_82E0FD6;
        }
        else if ((channels->flags & 0x40) && (channels->flags & 0x03))
        {
            channels->flags &= 0xfc;
            channels->envelopeCounter = channels->release;
            if ((s8)(channels->release & mask))
            {
                channels->changeFlags |= 1;
                if (ch != 3)
                {
                    evAdd = channels->release;
                }
                goto EC_MINUS;
            }
            else
            {
                goto loc_82E0F02;
            }
        }
        else
        {
loc_82E0ED0:
            if (channels->envelopeCounter == 0)
            {
                if (ch == 3)
                {
                    channels->changeFlags |= 1;
                }
                CgbModVol(channels);
                if ((channels->flags & 0x3) == 0)
                {
                    channels->envelopeVolume--;
                    if ((s8)(channels->envelopeVolume & mask) <= 0)
                    {
loc_82E0F02:
                        channels->envelopeVolume =
                            ((channels->envelopePeak * channels->echoVolume) + 0xFF) >> 8;
                        if (channels->envelopeVolume)
                        {
                            channels->flags |= 0x4;
                            channels->changeFlags |= 1;
                            goto loc_82E0FD6;
                        }
                        else
                        {
                            goto loc_82E0E82;
                        }
                    }
                    else
                    {
                        channels->envelopeCounter = channels->release;
                    }
                }
                else if ((channels->flags & 0x3) == 1)
                {
loc_82E0F3A:
                    channels->envelopeVolume = channels->sustainLevel;
                    channels->envelopeCounter = 7;
                }
                else if ((channels->flags & 0x3) == 2)
                {
                    int ev, sg;

                    channels->envelopeVolume--;
                    ev = (s8)(channels->envelopeVolume & mask);
                    sg = (s8)(channels->sustainLevel);
                    if (ev <= sg)
                    {
loc_82E0F5A:
                        if (channels->sustain == 0)
                        {
                            channels->flags &= 0xfc;
                            goto loc_82E0F02;
                        }
                        else
                        {
                            channels->flags--;
                            channels->changeFlags |= 1;
                            if (ch != 3)
                            {
                                evAdd = 8;
                            }
                            goto loc_82E0F3A;
                        }
                    }
                    else
                    {
                        channels->envelopeCounter = channels->decay;
                    }
                }
                else
                {
                    channels->envelopeVolume++;
                    if ((u8)(channels->envelopeVolume & mask) >= channels->envelopePeak)
                    {
loc_82E0F96:
                        channels->flags--;
                        channels->envelopeCounter = channels->decay;
                        if ((u8)(channels->envelopeCounter & mask))
                        {
                            channels->changeFlags |= 1;
                            channels->envelopeVolume = channels->envelopePeak;
                            if (ch != 3)
                            {
                                evAdd = channels->decay;
                            }
                        }
                        else
                        {
                            goto loc_82E0F5A;
                        }
                    }
                    else
                    {
                        channels->envelopeCounter = channels->attack;
                    }
                }
            }
        }
EC_MINUS:
        channels->envelopeCounter--;
        if (prevC15 == 0)
        {
            prevC15--;
            goto loc_82E0ED0;
        }
loc_82E0FD6:
        if (channels->changeFlags & 0x2)
        {
            if (ch < 4 && (channels->channelType & 0x08))
            {
                int biasH = (*(vu8 *)(0x4000000 + 0x89));
                if (biasH < 64)
                {
                    channels->frequency.value = (channels->frequency.value + 2) & 0x7fc;
                }
                else if (biasH < 128)
                {
                    channels->frequency.value = (channels->frequency.value + 1) & 0x7fe;
                }
            }
            if (ch != 4)
            {
                *nrx3ptr = channels->frequency.value;
            }
            else
            {
                *nrx3ptr = (*nrx3ptr & 0x08) | channels->frequency.value;
            }
            channels->frequencyControl = (channels->frequencyControl & 0xC0) + channels->frequency.bytes[1];
            *nrx4ptr = (s8)(channels->frequencyControl & mask);
        }
        if (channels->changeFlags & 1)
        {
            (*(vu8 *)(0x4000000 + 0x81)) =
                ((*(vu8 *)(0x4000000 + 0x81)) & ~channels->panningMask) | channels->panning;
            if (ch == 3)
            {
                *nrx2ptr = gCgbWaveVolumes[channels->envelopeVolume];
                if (channels->frequencyControl & 0x80)
                {
                    *nrx0ptr = 0x80;
                    *nrx4ptr = channels->frequencyControl;
                    channels->frequencyControl &= 0x7f;
                }
            }
            else
            {
                *nrx2ptr = (evAdd & 0xf) + (channels->envelopeVolume << 4);
                *nrx4ptr = channels->frequencyControl | 0x80;
                if (ch == 1 && !(*nrx0ptr & 0x08))
                {
                    *nrx4ptr = channels->frequencyControl | 0x80;
                }
            }
        }
LAST_LABEL:
        channels->changeFlags = 0;
    }
}

/* Sets a music player's tempo scale (0x100 = normal) and recomputes its effective tempo. */
void MPlayTempoControl(struct MusicPlayer *player, u16 tempoScale)
{
    u32 ident = player->magic;

    if (ident == SOUND_ENGINE_MAGIC)
    {
        player->tempoScale = tempoScale;
        player->tempo = (player->baseTempo * player->tempoScale) >> 8;
        player->magic = ident;
    }
}

/*
 * Sets the external volume of the music player tracks selected by the trackBits mask (0x100 =
 * normal).
 */
void MPlayVolumeControl(struct MusicPlayer *player, u16 trackBits, u16 volume)
{
    s32 i;
    u32 bit;
    struct MusicPlayerTrack *track;

    if (player->magic == SOUND_ENGINE_MAGIC)
    {
        player->magic++;
        i = player->trackCount;
        track = player->tracks;
        bit = 1;
        while (i > 0)
        {
            if ((trackBits & bit) && (track->flags & MUSIC_TRACK_FLAG_IN_USE))
            {
                track->volX = volume / 4;
                track->flags |= 3;
            }
            i--;
            track++;
            bit <<= 1;
        }
        player->magic = SOUND_ENGINE_MAGIC;
    }
}

/*
 * Sets the external pitch shift of the tracks selected by trackBits; the high byte is in semitones
 * and the low byte is the fraction.
 */
void MPlayPitchControl(struct MusicPlayer *player, u16 trackBits, s16 pitch)
{
    s32 i;
    u32 bit;
    struct MusicPlayerTrack *track;

    if (player->magic != SOUND_ENGINE_MAGIC)
        return;

    player->magic++;
    i = player->trackCount;
    track = player->tracks;
    bit = 1;
    while (i > 0)
    {
        if ((trackBits & bit) && (track->flags & MUSIC_TRACK_FLAG_IN_USE))
        {
            track->keyShiftX = pitch >> 8;
            track->pitX = pitch;
            track->flags |= MUSIC_TRACK_RECOMPUTE_PITCH;
        }
        i--;
        track++;
        bit <<= 1;
    }
    player->magic = SOUND_ENGINE_MAGIC;
}

/* Sets the external left/right panning of the music player tracks selected by trackBits. */
void MPlayPanpotControl(struct MusicPlayer *player, u16 trackBits, s8 pan)
{
    s32 i;
    u32 bit;
    struct MusicPlayerTrack *track;

    if (player->magic != SOUND_ENGINE_MAGIC)
        return;

    player->magic++;
    i = player->trackCount;
    track = player->tracks;
    bit = 1;
    while (i > 0)
    {
        if (trackBits & bit)
        {
            if (track->flags & MUSIC_TRACK_FLAG_IN_USE)
            {
                track->panX = pan;
                track->flags |= MUSIC_TRACK_RECOMPUTE_VOLUME;
            }
        }
        i--;
        track++;
        bit <<= 1;
    }
    player->magic = SOUND_ENGINE_MAGIC;
}

/*
 * Clears a track's current modulation value and LFO counter, and flags its pitch or volume for
 * recomputation.
 */
void MP_clear_modM(struct MusicPlayerTrack *track)
{
    track->lfoCounter = 0;
    track->modulationValue = 0;
    if (track->modulationType == 0)
    {
        track->flags |= MUSIC_TRACK_RECOMPUTE_PITCH;
    }
    else
    {
        track->flags |= MUSIC_TRACK_RECOMPUTE_VOLUME;
    }
}

/*
 * Sets the modulation depth of the tracks selected by trackBits, clearing the current modulation
 * if the depth is zero.
 */
void MPlayModDepthSet(struct MusicPlayer *player, u16 trackBits, u8 modDepth)
{
    s32 remaining;
    struct MusicPlayerTrack *track;
    u32 bit;

    if (player->magic == SOUND_ENGINE_MAGIC)
    {
        player->magic++;
        remaining = player->trackCount;
        track = player->tracks;
        bit = 1;
        while (remaining > 0)
        {
            if ((trackBits & bit) && (track->flags & MUSIC_TRACK_FLAG_IN_USE))
            {
                track->modulationDepth = modDepth;
                if (track->modulationDepth == 0)
                {
                    MP_clear_modM(track);
                }
            }
            remaining--;
            track++;
            bit <<= 1;
        }
        player->magic = SOUND_ENGINE_MAGIC;
    }
}

/*
 * Sets the modulation (LFO) speed of the tracks selected by trackBits, clearing the current
 * modulation if the speed is zero.
 */
void MPlayLFOSpeedSet(struct MusicPlayer *player, u16 trackBits, u8 lfoSpeed)
{
    s32 i;
    u32 bit;
    struct MusicPlayerTrack *track;

    if (player->magic == SOUND_ENGINE_MAGIC)
    {
        player->magic++;
        i = player->trackCount;
        track = player->tracks;
        bit = 1;
        while (i > 0)
        {
            if ((trackBits & bit) && (track->flags & MUSIC_TRACK_FLAG_IN_USE))
            {
                if ((track->lfoSpeed = lfoSpeed) == 0)
                {
                    MP_clear_modM(track);
                }
            }
            i--;
            track++;
            bit <<= 1;
        }
        player->magic = SOUND_ENGINE_MAGIC;
    }
}

/*
 * Song command that writes, adds, subtracts or compares bytes in the player's shared memory area;
 * a true comparison takes the branch, a false one skips the 4-byte branch address.
 */
void ply_memacc(struct MusicPlayer *mplayInfo, struct MusicPlayerTrack *track)
{
    u32 op;
    u8 *addr;
    u8 data;

    op = *track->cmdPtr;
    track->cmdPtr++;
    addr = (u8 *)mplayInfo->memoryArea + *track->cmdPtr;
    track->cmdPtr++;
    data = *track->cmdPtr;
    track->cmdPtr++;
    switch (op)
    {
    case 0:
        *addr = data;
        return;
    case 1:
        *addr += data;
        return;
    case 2:
        *addr -= data;
        return;
    case 3:
        *addr = ((u8 *)mplayInfo->memoryArea)[data];
        return;
    case 4:
        *addr += ((u8 *)mplayInfo->memoryArea)[data];
        return;
    case 5:
        *addr -= ((u8 *)mplayInfo->memoryArea)[data];
        return;
    case 6:
        if (*addr == data)
            goto cond_true;
        else
            goto cond_false;
        return;
    case 7:
        if (*addr != data)
            goto cond_true;
        else
            goto cond_false;
        return;
    case 8:
        if (*addr > data)
            goto cond_true;
        else
            goto cond_false;
        return;
    case 9:
        if (*addr >= data)
            goto cond_true;
        else
            goto cond_false;
        return;
    case 10:
        if (*addr <= data)
            goto cond_true;
        else
            goto cond_false;
        return;
    case 11:
        if (*addr < data)
            goto cond_true;
        else
            goto cond_false;
        return;
    case 12:
        if (*addr == ((u8 *)mplayInfo->memoryArea)[data])
            goto cond_true;
        else
            goto cond_false;
        return;
    case 13:
        if (*addr != ((u8 *)mplayInfo->memoryArea)[data])
            goto cond_true;
        else
            goto cond_false;
        return;
    case 14:
        if (*addr > ((u8 *)mplayInfo->memoryArea)[data])
            goto cond_true;
        else
            goto cond_false;
        return;
    case 15:
        if (*addr >= ((u8 *)mplayInfo->memoryArea)[data])
            goto cond_true;
        else
            goto cond_false;
        return;
    case 16:
        if (*addr <= ((u8 *)mplayInfo->memoryArea)[data])
            goto cond_true;
        else
            goto cond_false;
        return;
    case 17:
        if (*addr < ((u8 *)mplayInfo->memoryArea)[data])
            goto cond_true;
        else
            goto cond_false;
        return;
    default:
        return;
    }
cond_true:
    {
        void (*func)(struct MusicPlayer *, struct MusicPlayerTrack *);
        func = gSongCommandGoto;
        func(mplayInfo, track);
        return;
    }
cond_false:
    track->cmdPtr += 4;
}

/*
 * Song command that reads an extended command number and calls its handler from the extended
 * command table.
 */
void ply_xcmd(struct MusicPlayer *player, struct MusicPlayerTrack *track)
{
    u32 command;

    command = *track->cmdPtr;
    track->cmdPtr++;
    gExtendedSongCommands[command](player, track);
}

/*
 * Handler for unused extended song commands; forwards to the first entry of the song command jump
 * table.
 */
void ply_xxx(s32 mplayInfo, s32 track)
{
    ((void (*)(s32, s32))gSongCommandTable[0])(mplayInfo, track);
}

/* Extended song command that sets the track instrument's 32-bit wave data pointer. */
void ply_xwave(s32 player, struct MusicPlayerTrack *track)
{
    u32 wave;
    u8 *cmd = track->cmdPtr;
    u32 secondByte;
    u32 thirdByte;
    u32 fourthByte;

    wave &= 0xFFFFFF00;
    wave |= cmd[0];
    secondByte = cmd[1] << 8;
    wave &= 0xFFFF00FF;
    wave |= secondByte;
    thirdByte = cmd[2] << 16;
    wave &= 0xFF00FFFF;
    wave |= thirdByte;
    fourthByte = cmd[3] << 24;
    wave &= 0x00FFFFFF;
    wave |= fourthByte;
    track->tone.wav = (struct WaveData *)wave;
    track->cmdPtr = cmd + 4;
}

/* Extended song command that sets the track instrument's type. */
void ply_xtype(s32 player, struct MusicPlayerTrack *track)
{
    short type;

    type = (u8)(*track->cmdPtr);
    track->tone.type = type;
    track->cmdPtr = track->cmdPtr + 1;
}

/* Extended song command that sets the track instrument's envelope attack. */
void ply_xatta(s32 player, struct MusicPlayerTrack *track)
{
    short attack;

    attack = (u8)(*track->cmdPtr);
    track->tone.attack = attack;
    track->cmdPtr = track->cmdPtr + 1;
}

/* Extended song command that sets the track instrument's envelope decay. */
void ply_xdeca(s32 player, struct MusicPlayerTrack *track)
{
    u8 decay;

    decay = (u8)(*track->cmdPtr);
    track->tone.decay = decay;
    track->cmdPtr = track->cmdPtr + 1;
}

/* Extended song command that sets the track instrument's envelope sustain. */
void ply_xsust(s32 player, struct MusicPlayerTrack *track)
{
    unsigned int sustain;

    sustain = (u8)(*track->cmdPtr);
    track->tone.sustain = sustain;
    track->cmdPtr = track->cmdPtr + 1;
}

/* Extended song command that sets the track instrument's envelope release. */
void ply_xrele(s32 player, struct MusicPlayerTrack *track)
{
    u8 release;

    release = *track->cmdPtr;
    track->tone.release = release;
    track->cmdPtr = track->cmdPtr + 1;
}

/* Extended song command that sets the track's echo volume. */
void ply_xiecv(s32 player, struct MusicPlayerTrack *track)
{
    u8 *cmdPtr;

    cmdPtr = track->cmdPtr;
    track->echoVolume = (u8)*cmdPtr;
    track->cmdPtr = cmdPtr + 1;
}

/* Extended song command that sets the track's echo length. */
void ply_xiecl(s32 player, struct MusicPlayerTrack *track)
{
    u8 *cmdPtr;

    cmdPtr = track->cmdPtr;
    track->echoLength = (u8)*cmdPtr;
    track->cmdPtr = cmdPtr + 1;
}

/* Extended song command that sets the track instrument's sound length. */
void ply_xleng(s32 player, struct MusicPlayerTrack *track)
{
    u8 length;

    length = (u8)(*track->cmdPtr);
    track->tone.length = length;
    track->cmdPtr = track->cmdPtr + 1;
}

/* Extended song command that sets the track instrument's pan/sweep byte. */
void ply_xswee(s32 player, struct MusicPlayerTrack *track)
{
    short panSweep;

    panSweep = (u8)(*track->cmdPtr);
    track->tone.pan_sweep = panSweep;
    track->cmdPtr = track->cmdPtr + 1;
}

/* Empty function referenced by the sound engine's initialisation. */
void DummyFunc_rev(void)
{
}
