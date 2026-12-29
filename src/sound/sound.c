/*
 * Sound system: volume settings, sound effect and music playback, sound engine updates and the
 * music fade-out task.
 */

#include "system.h"
#include "menu.h"
#include "versus.h"
#include "sound.h"
#include "lib.h"

#define NORMAL_VOLUME 0x100 /* 0x100 is 100% volume, 0 is muted */
#define NO_SONG       0xFFFF
#define ALL_TRACKS    0xFFFF /* every track of a music player */

/* Frame count after which the music fade-out task stops updating. */
#define MUSIC_FADE_WAIT_FRAMES 30

extern u16 gSoundEffectVolume;
extern u16 gMusicVolume;
extern u16 gSelectedMusic;
extern u16 gPlayingMusic;
extern s32 gSoundSampleRateModes[];
extern u8 gMusicFadeOutScript;
extern u8 gSoundEffectVolumeScript;
extern struct MusicPlayer gMusicPlayerSe1;
extern struct MusicPlayer gMusicPlayerSe2;
extern struct MusicPlayer gMusicPlayerSe5;
extern struct MusicPlayer gMusicPlayerSe6;
extern struct MusicPlayer gMusicPlayerSe7;

s32 SoundVSync_rev01();

/* Sets the volume of sound effects to volume; 0x100 is normal and 0 turns them off. */
void SetSoundEffectVolume(s16 volume)
{
    gSoundEffectVolume = volume;
}

/* Sets the volume of the background music to volume; 0x100 is normal. */
void SetMusicVolume(s16 volume)
{
    gMusicVolume = volume;
}

/*
 * Sets both volume settings to normal, initialises the sound engine and marks that no music is
 * selected or playing.
 */
void InitSound(void)
{
    SetSoundEffectVolume(NORMAL_VOLUME);
    SetMusicVolume(NORMAL_VOLUME);
    m4aSoundInit();
    gSelectedMusic = NO_SONG;
    gPlayingMusic = NO_SONG;
}

/* Sets the sound engine's sample rate from entry mode of the table of sample rate mode values. */
void SetSoundSampleRate(s32 mode)
{
    SoundMode_rev01(gSoundSampleRateModes[mode]);
}

/* Sets the maximum number of sampled sound channels to channels in the sound mode. */
void SetSoundMaxChannels(s32 channels)
{
    SoundMode_rev01(channels << 8);
}

/* Restarts the sound engine's output after it was suspended. */
void ResumeSoundOutput(void)
{
    SoundVSyncOn_rev01();
}

/* Suspends the sound engine's output: stops the sound DMAs and clears the sample buffer. */
void SuspendSoundOutput(void)
{
    SoundVSyncOff_rev01();
}

/*
 * Calls the sound library's vertical blank routine, which keeps the sound DMAs in step with the
 * screen.
 */
void UpdateSoundVSync(void)
{
    SoundVSync_rev01();
}

/* Empty function called once per frame by the menu, map and battle main callbacks. */
void MainCallbackStub(void)
{
}

/* Runs the sound engine's main update; called at each vertical blank. */
void UpdateSound(void)
{
    m4aSoundMain();
}

/*
 * Applies the sound effect volume setting to all tracks of the seven music players used for sound
 * effects.
 */
void ApplySoundEffectVolume(void)
{
    MPlayVolumeControl(&gMusicPlayerSe1, ALL_TRACKS, gSoundEffectVolume);
    MPlayVolumeControl(&gMusicPlayerSe2, ALL_TRACKS, gSoundEffectVolume);
    MPlayVolumeControl(&gMusicPlayerSe3, ALL_TRACKS, gSoundEffectVolume);
    MPlayVolumeControl(&gMusicPlayerSe4, ALL_TRACKS, gSoundEffectVolume);
    MPlayVolumeControl(&gMusicPlayerSe5, ALL_TRACKS, gSoundEffectVolume);
    MPlayVolumeControl(&gMusicPlayerSe6, ALL_TRACKS, gSoundEffectVolume);
    MPlayVolumeControl(&gMusicPlayerSe7, ALL_TRACKS, gSoundEffectVolume);
}

/*
 * Plays sound effect number soundNum unless the effect volume is 0 or the number is 0; if the
 * volume is not normal, starts a task that applies it shortly afterwards.
 */
void StartSoundEffect(s16 soundNum)
{
    s16 soundEffect;

    soundEffect = soundNum;
    if (gSoundEffectVolume != 0)
    {
        if ((u16)soundEffect != 0)
            m4aSongNumStart(soundEffect);
        if ((gSoundEffectVolume != NORMAL_VOLUME) && (FindTaskByScript(&gSoundEffectVolumeScript) == NO_TASK))
            CreateTask(&gSoundEffectVolumeScript, 0);
    }
}

/* Plays sound effect number soundNum; simple wrapper around StartSoundEffect used by most of the game. */
void PlaySoundEffect(s16 soundNum)
{
    StartSoundEffect(soundNum);
}

/*
 * Plays music number songNum if the music option of the current game is on; otherwise only remembers
 * it as the selected music.
 */
void PlayMusicIfEnabled(u16 songNum)
{
    u16 music;

    music = songNum;
    if (gGameState.musicOption != 0)
    {
        PlayMusic((s16)music);
        return;
    }
    gSelectedMusic = music;
    gPlayingMusic = NO_SONG;
}

/*
 * Starts music number songNum unless it is already playing, cancelling any fade-out task, and
 * applies the music volume setting.
 */
void PlayMusic(s32 songNum)
{
    s16 song;

    song = songNum;
    if (gPlayingMusic != (s16)song)
    {
        EndTaskByScript(&gMusicFadeOutScript);
        m4aSongNumStart(song);
        gSelectedMusic = song;
        gPlayingMusic = song;
        if (gMusicVolume != NORMAL_VOLUME)
            MPlayVolumeControl(&gMusicPlayerBgm, ALL_TRACKS, gMusicVolume);
    }
}

/* Stops all music players at once, sound effects included, and marks that no music is playing. */
void StopAllSound(void)
{
    gPlayingMusic = NO_SONG;
    m4aMPlayAllStop();
}

/*
 * Task update function that counts the frames of the music fade-out, and stops being called once
 * the count passes 30.
 */
void WaitMusicFadeOut(struct Task *task)
{
    u16 frameCount;

    frameCount = task->work.musicFadeOut.frameCount;
    task->work.musicFadeOut.frameCount = frameCount + 1;
    if ((s16)frameCount > MUSIC_FADE_WAIT_FRAMES)
        task->updateFunction = 0;
}

/* Marks that no music is playing; first step of the music fade-out task. */
void ClearPlayingMusic(void)
{
    gPlayingMusic = NO_SONG;
}

/* Starts fading out the background music and creates the task that waits for the end of the fade. */
void FadeOutMusic(void)
{
    m4aMPlayFadeOut(&gMusicPlayerBgm, 2);
    CreateTask(&gMusicFadeOutScript, 0);
}

/*
 * Task script step that fades out the background music only if the shared script flag, set when a
 * screen is cancelled, is 0.
 */
void FadeOutMusicUnlessCancelled(void)
{
    if (*(u16 *)&gScriptCancelRequested == 0)
    {
        m4aMPlayFadeOut(&gMusicPlayerBgm, 2);
        CreateTask(&gMusicFadeOutScript, 0);
    }
}

/* Returns 1 while the music fade-out task exists, otherwise 0. */
s32 IsMusicFadingOut(void)
{
    if (FindTaskByScript(&gMusicFadeOutScript) == NO_TASK)
        return 0;
    return 1;
}

/* Plays the last selected music again, if there is one. */
void ResumeMusic(void)
{
    if (gSelectedMusic != NO_SONG)
        PlayMusic((s16)gSelectedMusic);
}

/*
 * Plays the last selected music again, if there is one and the music option of the current game is
 * on.
 */
void ResumeMusicIfEnabled(void)
{
    if (gSelectedMusic != NO_SONG)
        ((void (*)(s16))PlayMusicIfEnabled)(gSelectedMusic);
}

/* Empty function with no known caller. */
void nullsub_803D9EC(void)
{
}

/* Empty function with no known caller. */
void nullsub_803D9F0(void)
{
}
