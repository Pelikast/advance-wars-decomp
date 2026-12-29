#ifndef SOUND_H
#define SOUND_H

/* Sound and music of the game. */

#include "constants.h"

struct Task;

/* ---- functions ---- */

/* sound/sound.c */
void SetSoundEffectVolume(s16 volume);
void SetMusicVolume(s16 volume);
void InitSound(void);
void SetSoundSampleRate(s32 mode);
void SetSoundMaxChannels(s32 channels);
void ResumeSoundOutput(void);
void SuspendSoundOutput(void);
void UpdateSoundVSync(void);
void MainCallbackStub(void);
void UpdateSound(void);
void ApplySoundEffectVolume(void);
void StartSoundEffect(s16 soundNum);
void PlaySoundEffect(s16 soundNum);
void PlayMusicIfEnabled(u16 songNum);
void PlayMusic(s32 songNum);
void StopAllSound(void);
void WaitMusicFadeOut(struct Task *task);
void ClearPlayingMusic(void);
void FadeOutMusic(void);
void FadeOutMusicUnlessCancelled(void);
s32 IsMusicFadingOut(void);
void ResumeMusic(void);
void ResumeMusicIfEnabled(void);
void nullsub_803D9EC(void);
void nullsub_803D9F0(void);

#endif /* SOUND_H */
