#ifndef GRAPHICS_H
#define GRAPHICS_H

/* Graphics: display registers, tilemaps, palettes, sprites and screen transitions. */

#include "constants.h"

struct BgSetup;
struct PriorityListEntry;
struct QueuedAttributes;
struct SpritePart;
struct Task;

/* 16-bit register; a few functions read or write it whole as a u16, or one byte at a time */
struct BlendControl
{
    /* 0x00 */ u8 firstTargetBg0:1; /* first target = layers in front, the ones that are changed */
    /* 0x00 */ u8 firstTargetBg1:1;
    /* 0x00 */ u8 firstTargetBg2:1;
    /* 0x00 */ u8 firstTargetBg3:1;
    /* 0x00 */ u8 firstTargetSprites:1;
    /* 0x00 */ u8 firstTargetBackdrop:1;
    /* 0x00 */ u8 effect:2; /* 0 = none, 1 = translucent, 2 = brighten, 3 = darken */
    /* 0x01 */ u8 secondTargetBg0:1; /* second target = layers seen through the first target */
    /* 0x01 */ u8 secondTargetBg1:1;
    /* 0x01 */ u8 secondTargetBg2:1;
    /* 0x01 */ u8 secondTargetBg3:1;
    /* 0x01 */ u8 secondTargetSprites:1;
    /* 0x01 */ u8 secondTargetBackdrop:1;
    /* 0x01 */ u8 unusedBits:2; /* not used by the hardware */
};

/*
 * Buffered control register of one background, with the bit layout of the hardware registers 0x04000008 to
 * 0x0400000E; only 2 bytes are used and they are sometimes read or written as one u16.
 */
struct BgControl
{
    /* 0x00 */ u8 priority:2; /* 0 = in front, 3 = behind */
    /* 0x00 */ u8 tilesetBlock:2; /* address of the tile graphics in video memory, in units of 0x4000 bytes */
    /* 0x00 */ u8 unk00Bit4:2; /* not used by the hardware */
    /* 0x00 */ u8 mosaic:1; /* 1 = mosaic effect on */
    /* 0x00 */ u8 is256Colors:1; /* 0 = 16 palettes of 16 colors, 1 = one palette of 256 colors */
    /* 0x01 */ u8 tilemapBlock:5; /* address of the tilemap in video memory, in units of 0x800 bytes */
    /* 0x01 */ u8 wraparound:1; /* rotation and scaling backgrounds only: 1 = the picture repeats past its edges */
    /* 0x01 */ u8 tilemapSize:2; /* 0 = 32x32 tiles, 1 = 64x32, 2 = 32x64, 3 = 64x64; with rotation and scaling, 16, 32, 64 or 128 tiles square */
};

/*
 * Buffered display control register, with the bit layout of the hardware register 0x04000000: video mode,
 * forced blank, layers shown and windows; only 2 bytes are used and they are sometimes read or written as
 * one 16-bit value.
 */
struct DisplayControl
{
    /* 0x00 */ u8 videoMode:3; /* 0 = four tile backgrounds, 1 and 2 = with rotation and scaling, 3 to 5 = bitmap */
    /* 0x00 */ u8 unk00Bit3:1; /* Game Boy Color mode in the hardware, reserved for the BIOS */
    /* 0x00 */ u8 bitmapFrame:1; /* frame shown in video modes 4 and 5 */
    /* 0x00 */ u8 hblankOamAccess:1; /* 1 = sprite memory can be written during horizontal blank */
    /* 0x00 */ u8 linearSpriteTiles:1; /* 0 = sprite tiles laid out in two dimensions, 1 = one after the other */
    /* 0x00 */ u8 forcedBlank:1; /* 1 = screen blanked */
    /* 0x01 */ u8 showBg0:1;
    /* 0x01 */ u8 showBg1:1;
    /* 0x01 */ u8 showBg2:1;
    /* 0x01 */ u8 showBg3:1;
    /* 0x01 */ u8 showSprites:1;
    /* 0x01 */ u8 window0Enabled:1;
    /* 0x01 */ u8 window1Enabled:1;
    /* 0x01 */ u8 spriteWindowEnabled:1;
};

/* First two halfwords of a sprite animation */
struct SpriteAnimationStateFields
{
    /* 0x00 */ u16 unk00; /* 0 when created */
    /* 0x02 */ u16 flags; /* state flags, 0 when created */
};

/* The same 4 bytes, as two fields or as one 32-bit value */
union SpriteAnimationState
{
    struct SpriteAnimationStateFields fields;
    s32 word; /* both fields at once */
};

/* Sprite attributes seen as bit fields; the bit positions are deduced from the code and need checking */
struct SpriteAttributeBits
{
    /* 0x00 */ u8 unk30;
    /* 0x01 */ u8 unk31Bit0:4;
    /* 0x01 */ s8 isHidden:1; /* signed: -1 = the sprite is not drawn */
    /* 0x01 */ s8 isBlinking:1; /* signed: -1 = drawn only on odd frames */
    /* 0x01 */ u8 unk31Bit6:2;
    /* 0x02 */ u8 unk32[6];
};

/* 8 bytes of sprite attributes */
union SpriteAttributes
{
    struct SpriteAttributeBits bits;
    u32 words[2];
    u64 all; /* the 8 bytes at once, to copy or clear them */
};

struct SpriteAnimation
{
    /* 0x00 */ union SpriteAnimationState state; /* 0 when created */
    /* 0x04 */ s16 *script; /* start of the script, jump commands count from here */
    /* 0x08 */ s16 *currentCommand; /* current place in the script, 0 = free entry */
    /* 0x0c */ s32 offsetX; /* added to x, pixels with 8 fractional bits */
    /* 0x10 */ s32 offsetY; /* added to y, pixels with 8 fractional bits */
    /* 0x14 */ s32 x; /* base position, pixels with 8 fractional bits */
    /* 0x18 */ s32 y; /* base position, pixels with 8 fractional bits */
    /* 0x1c */ s16 delay; /* frames left before the next script command */
    /* 0x1e */ u8 priority; /* drawing priority given to the sprite queue */
    /* 0x1f */ u8 filler1F[1];
    /* 0x20 */ void **frameTable; /* sprite template of each frame */
    /* 0x24 */ u16 frameNumber; /* index in frameTable */
    /* 0x26 */ u16 drawFlags; /* bit 0 = rotated and scaled */
    /* 0x28 */ u8 transformSlot; /* 0 to 31 */
    /* 0x29 */ u8 filler29[3];
    /* 0x2c */ s32 signal; /* 12-bit value set by script command 0xE000, 0 when created */
    /* 0x30 */ union SpriteAttributes attributes; /* added to those of the sprite template */
    /* 0x38 */ s16 taskNumber; /* task that owns the sprite, -1 = none */
    /* 0x3a */ s16 matrixSlot; /* hardware rotation/scaling matrix, -1 = none */
    /* 0x3c */ s16 scaleX; /* 0x100 = normal size; also read as u16 */
    /* 0x3e */ s16 scaleY; /* 0x100 = normal size; signed like scaleX, also read as u16 */
    /* 0x40 */ s16 angle; /* rotation, 0 when created */
    /* 0x42 */ u8 filler42[2];
    /* 0x44 */ void (*callback)(); /* 0 = none */
    /* 0x48 */ void *animationSet; /* frame table pointer followed by the script pointers */
};

/*
 * Buffered copy of the register that chooses what is shown inside windows 0 and 1 (WININ, 0x04000048): one
 * byte per window, with one bit per background, one for the sprites and one for color blending; only 2
 * bytes are used.
 */
struct WindowInsideControl
{
    /* 0x00 */ u8 window0Bg0:1; /* 1 = background 0 shown inside window 0 */
    /* 0x00 */ u8 window0Bg1:1;
    /* 0x00 */ u8 window0Bg2:1;
    /* 0x00 */ u8 window0Bg3:1;
    /* 0x00 */ u8 window0Sprites:1; /* 1 = sprites shown inside window 0 */
    /* 0x00 */ u8 window0Blend:1; /* 1 = color blending active inside window 0 */
    /* 0x00 */ u8 window0Unused:2; /* no effect in the hardware register */
    /* 0x01 */ u8 window1Bg0:1; /* 1 = background 0 shown inside window 1 */
    /* 0x01 */ u8 window1Bg1:1;
    /* 0x01 */ u8 window1Bg2:1;
    /* 0x01 */ u8 window1Bg3:1;
    /* 0x01 */ u8 window1Sprites:1; /* 1 = sprites shown inside window 1 */
    /* 0x01 */ u8 window1Blend:1; /* 1 = color blending active inside window 1 */
    /* 0x01 */ u8 window1Unused:2; /* no effect in the hardware register */
};

/*
 * Position in pixels, used for the displayed map cursor: x and y as two 16-bit values, or both at once as
 * one 32-bit value.
 */
struct PixelCoordinates
{
    /* 0x00 */ u16 x; /* pixels, map cell * 16 when the cursor is at rest; also read as s16 */
    /* 0x02 */ u16 y; /* pixels, map cell * 16 when the cursor is at rest; also read as s16 */
};

union PixelPositionValue
{
    struct PixelCoordinates axis; /* x and y separately */
    s32 both; /* x and y read together, x in the low half */
};

struct PixelPosition
{
    /* 0x00 */ union PixelPositionValue pos;
};

/*
 * Settings of one of the 32 sprite rotation/scaling slots (0x10 bytes): current scale and angle, and their
 * gradual changes.
 */
struct SpriteTransform
{
    /* 0x00 */ s16 scaleX; /* 0x100 = normal size */
    /* 0x02 */ s16 scaleY; /* 0x100 = normal size */
    /* 0x04 */ s16 angle; /* degrees */
    /* 0x06 */ u16 scaleFramesLeft; /* frames left of the scale change, 0 = no change under way */
    /* 0x08 */ s16 targetScaleX; /* scaleX at the end of the change */
    /* 0x0a */ s16 targetScaleY; /* scaleY at the end of the change */
    /* 0x0c */ u16 angleFramesLeft; /* frames left of the angle change, 0 = no change under way */
    /* 0x0e */ s16 targetAngle; /* angle at the end of the change, degrees */
};

/*
 * One of the 8 corners of the 3D cube (0x18 bytes): its original position, then its position after
 * rotation.
 */
struct Vector3
{
    /* 0x00 */ s32 x;
    /* 0x04 */ s32 y;
    /* 0x08 */ s32 z;
};

struct CubeVertex
{
    /* 0x00 */ struct Vector3 position; /* original position, never rotated */
    /* 0x0c */ struct Vector3 rotatedPosition; /* position after rotation, 7 fractional bits when drawn (value >> 7 = pixels) */
};

/*
 * One entry of the sprite drawing queue (0x14 bytes): position, sprite template or drawing function,
 * parameter, task number and extra sprite attributes.
 */
struct SpriteQueueEntry
{
    /* 0x00 */ u16 x; /* pixels, or first value given to a drawing function */
    /* 0x02 */ u16 y; /* pixels, or second value given to a drawing function */
    /* 0x04 */ u32 templateAndFlags; /* address of the sprite template; 0x40000000 = transformed sprite, 0x80000000 = address of a drawing function instead */
    /* 0x08 */ u16 parameter; /* very likely the rotation/scaling slot of a transformed sprite, or the parameter of a drawing function; 0 for a normal sprite */
    /* 0x0a */ u16 taskNumber; /* task that owns the sprite, 0xFFFF (-1) = none */
    /* 0x0c */ s64 attributes; /* sprite attributes added to those of the template, including the mosaic and 256-color bits */
};

/*
 * Head of the list of sprites waiting to be drawn (8 bytes), sorted by ascending priority: number of
 * entries used and first entry.
 */
struct SpriteQueue
{
    /* 0x00 */ s16 count; /* entries used, 0x81 at most; not lowered when an entry is taken, back to 0 when the queue is reset */
    /* 0x02 */ u8 filler02[2];
    /* 0x04 */ struct PriorityListEntry *first; /* next entry to take, 0 = empty list */
};

/*
 * Set of sprite animations: the frame table shared by all of them, followed by one script pointer per
 * animation number.
 */
struct SpriteAnimationSet
{
    /* 0x00 */ void *frameTable; /* frames used by all the scripts of the set */
    /* 0x04 */ void *scripts[1]; /* indexed by animation number; the real length depends on the set */
};

/* One of the 6 faces of the 3D cube (8 bytes): sprite tile attribute and the numbers of its four corners. */
struct CubeFace
{
    /* 0x00 */ u16 tileAttribute; /* sprite tile attribute used to draw the face */
    /* 0x02 */ u8 vertexIndices[4]; /* corners of the face, 0 to 7, index in the array of struct CubeVertex */
    /* 0x06 */ u8 filler06[2];
};

/*
 * One cell of the range opening animation (8 bytes): it moves from the move destination to its own place in
 * 8 frames.
 */
struct RangeExpandCell
{
    /* 0x00 */ s16 x; /* pixels on the map, starts at the move destination */
    /* 0x02 */ s16 y; /* pixels on the map, starts at the move destination */
    /* 0x04 */ s16 speedX; /* pixels per frame, 2 for each cell of distance */
    /* 0x06 */ s16 speedY; /* pixels per frame, 2 for each cell of distance */
};

/* ---- variables ---- */

extern s8 gPaletteFadeSteps[32];
extern u8 gPaletteFadeColors[0x200][3];
extern u16 gOamBuffer[0x200];
extern struct SpriteTransform gSpriteTransforms[];
extern u8 gPaletteUpdatePending;
extern vu16 gCommittedDialogueBlendCnt;
extern u16 gCommittedBg2ScrollY;
extern vu16 gCommittedDialogueBlendBrightness;
extern vu16 gCommittedBlendBrightness;
extern vu16 gCommittedDialogueBlendWeightA;
extern struct BgControl gDialogueBg0Cnt;
extern u16 gReservedSpriteCount;
extern struct BgControl gBg1Cnt;
extern vu16 gCommittedBlendWeightB;
extern u16 gCommittedDialogueBg0ScrollY;
extern struct DisplayControl gDialogueDispCnt;
extern u16 gCommittedBlendCnt;
extern u16 gCommittedDialogueBg2Cnt;
extern struct BgControl gDialogueBg2Cnt;
extern s8 gDispStat;
extern u8 gWindow1Bottom;
extern u16 gCommittedBg0ScrollX;
extern s16 gDialogueBg2ScrollY;
extern s32 gBg2Affine;
extern u8 gWindow1Right;
extern u16 gCommittedBg0ScrollY;
extern struct SpriteAnimation gSpriteAnimations[];
extern u32 gSpriteAnimationScripts[];
extern s32 gSpriteQueueCount;
extern struct BgControl gBg3Cnt;
extern u8 gWindow1Top;
extern struct BlendControl gDialogueBlendCnt;
extern u16 gQueuedSpriteOamEnd;
extern u8 gWindow1Left;
extern struct BgControl gBg0Cnt;
extern u16 gCommittedDialogueDispCnt;
extern u16 gCommittedBg0Cnt;
extern u16 gCommittedDialogueBg2ScrollY;
extern u16 gCommittedDispCnt;
extern u16 gCommittedDialogueBg0Cnt;
extern s32 gBg3Affine;
extern vu16 gCommittedDialogueBlendWeightB;
extern u16 gDialogueBlendBrightness;
extern u16 gCommittedBg2ScrollX;
extern u16 gCommittedBg2Cnt;
extern s16 gDialogueBg0ScrollY;
extern struct WindowInsideControl gWindowInside;
extern struct BgControl gBg2Cnt;
extern vu16 gCommittedBlendWeightA;
extern struct DisplayControl gDispCnt;
extern struct BlendControl gBlendCnt;
extern struct PixelPosition gCursorPixelPosition;
extern u8 gCursorPalette;
extern u8 gFadeInTaskScript;
extern u8 gRangeExpandTask;

/* ---- functions ---- */

/* graphics/screen_transition.c */
void MarkScreenHidden(void);
void ResetBlending(void);
void BlackOutScreen(void);
void InitFadeOut(void);
void UpdateFadeOut(void);
void InitFadeIn(void);
void UpdateFadeIn(void);
void UpdateWipeWindowOnHBlank(void);
void InitWipeOut(struct Task *task);
void SetupWipeWindowLayers(void);
void SetWindow0FullScreen(void);
void InitWipeIn(struct Task *task);
void ClearFadeEffect(void);
void ApplyWipePosition(void);
void UpdateWipeOut(struct Task *task);
void UpdateWipeIn(struct Task *task);
void EndWipe(struct Task *task);
void StartFadeOutToBlack(u16 speed);
void StartFadeInFromBlack(u16 speed);
void StartFadeOutToWhite(u16 speed);
void StartFadeInFromWhite(u16 speed);
void StartWipeOut(u16 speed);
void StartWipeIn(u16 speed);
s32 IsScreenTransitionActive(void);
void InitFixedFadeOutToWhite(void);
void UpdateFixedFadeOutToWhite(void);
void InitFixedFadeInFromWhite(void);
void UpdateFixedFadeInFromWhite(void);

/* graphics/display_registers.c */
void ResetBgRegisters(void);
void ResetBlendRegisters(void);
void ResetWindowRegisters(void);
void ResetDisplayRegisters(void);
void WriteDisplayRegisters(void);
void CopyDisplayRegisterBuffers(void);
void InitDisplayRegisters(void);
void CommitDisplayRegisters(void);
void SetVBlankIrqFlag(void);
void EnableForcedBlank(void);
void DisableForcedBlank(void);
void InitBrightnessEffect(void);
void ToggleBrightnessEffect(void);

/* graphics/tilemap.c */
void AddToTilemapEntries(u16 *entries, u32 size, s16 offset);
void CopyTilemapWithOffset(u16 *block, u16 *dst, u16 size, u16 offset);
void FillTilemapEntries(u16 *entries, s16 size, u16 value);
void DrawTilemapRect(u16 *dest, u16 *src, u16 x, u16 y, u16 attr);
void FillTilemapRect(u16 *tilemap, s32 x, u16 y, s32 width, s32 height, s32 fill);
void SetBgTilemapAddress(struct BgControl *bg, u32 address);
void SetBgTilesetAddress(struct BgControl *bg, u32 address);
void SetBgTilemapSize(struct BgControl *bg, s32 size);

/* graphics/display_registers_2.c */
void SetupBackgrounds(struct BgSetup *setup);

/* graphics/palette.c */
void CopyPendingPalettes(void);
void RequestPaletteUpdate(void);
void CopyToPaletteBuffer(s32 colors, s32 paletteOffset, u16 size);
void LoadPalette(s32 colors, s32 paletteOffset, u16 size);
void CopyToPaletteBufferAlt(s32 colors, s32 paletteOffset, u16 size);
void LoadPaletteAlt(s32 colors, s32 paletteOffset, u16 size);
void LoadPaletteImmediately(s32 colors, u16 paletteOffset, u16 size);
void ClearPaletteFades(void);
void StartPaletteFadeWithColors(u16 *colors, u16 startPalette, u16 count, u8 step);
void SetPaletteFadeSteps(u16 startPalette, u16 count, u8 step);
void StartScreenFadeFromNormal(u8 step);
void StartScreenFadeFromBlack(u8 step);
void StartPaletteFadeFromNormal(u8 palette, s8 step);
void StartAllPaletteFadesFromNormal(s8 step);
void StartPaletteFadeFromWhite(u8 palette, s8 step);
void StartAllPaletteFadesFromWhite(s8 step);
void UpdatePaletteFades(void);

/* graphics/tilemap_update.c */
void ClearTilemapUpdateRequests(void);
void RequestBgTilemapUpdate(u8 bg);
void RequestBg0TilemapUpdate(void);
void RequestBg1TilemapUpdate(void);
void RequestBg2TilemapUpdate(void);
void RequestBg3TilemapUpdate(void);
void CopyPendingTilemaps(void);
void ClearBg0TilemapBuffer(void);
void ClearBg1TilemapBuffer(void);
void ClearBg2TilemapBuffer(void);

/* graphics/sprite_task.c */
void EnableSpriteTaskTransform(s16 taskNumber);
void DisableSpriteTaskTransform(s16 taskNumber);
void EnableSpriteTaskDoubleSize(s16 taskNumber);
void DisableSpriteTaskDoubleSize(s16 taskNumber);
void CallSpriteAnimationCallback(s16 index, u16 *callbackArg);
void EndAllSpriteAnimations(void);

/* graphics/sprite_oam.c */
u8 ReadOamBufferByte(s32 position);
void WriteOamBufferByte(s32 position, u8 byte);
u16 *GetOamBuffer(void);
void InitSprites(void);
void DrawQueuedSprites(void);
void CopyOamBufferToHardware(void);
u16 GetOamBufferCount(void);
void HideOamBufferEntries(s32 firstEntry, s32 entryCount);
void HideAllOamBufferEntries(void);
void SetSpriteTransformMatrix(s32 slot, u16 pa, u16 pb, u16 pc, u16 pd);
s32 AllocateAnimationTransformSlot(void);
void FreeAnimationTransformSlot(s32 slot);
void UpdateSpriteTransformMatrix(s32 slot);
void SetSpriteTransform(s32 slot, s16 scaleX, s16 scaleY, s16 angle);
void SetSpriteScale(s32 slot, s16 scaleX, s16 scaleY);
void SetSpriteAngle(s32 slot, s16 angle);
void StartSpriteScaleChange(s32 slot, s16 frames, s16 targetScaleX, s16 targetScaleY);
void StartSpriteAngleChange(s32 slot, s16 frames, s16 targetAngle);
void UpdateSpriteTransforms(void);

/* graphics/sprite_queue.c */
u16 GetSpriteTemplatePartCount(u16 *template);
s32 QueueSpriteWithAttributes(s32 priority, s32 x, s32 y, s32 template, s64 attributes, s16 taskNumber);
s32 GetSpriteSizeFromAttribute(s32 attribute);
s32 WriteSpriteToOamBuffer(s32 firstEntry, s32 x, s32 y, u16 *template, s32 slot);
s32 QueueTransformedSprite(s32 priority, s32 x, s32 y, s32 template, u32 parameter);
s32 WriteTransformedSpriteToOamBuffer(s32 firstEntry, s32 x, s32 y, u16 *template, s32 slot);
s32 QueueDrawCallbackWithParam(s32 priority, s32 firstValue, s32 secondValue, s32 function, u32 parameter);
s32 QueueSpriteWithDefaultAttributes(s32 priority, s32 x, s32 y, s32 template);
void HideSpriteTemplateParts(s32 firstEntry, u16 *template);
void CallSpritePartCallback(void);
s32 WriteAnimatedSpriteToOamBuffer(s16 firstEntry, s16 x, s16 y, u16 *template, struct SpritePart added,
                                   s16 taskNumber);
s32 QueueSpriteForTask(s32 priority, s32 x, s32 y, s32 template, struct QueuedAttributes attributes,
                       s16 taskNumber);
s32 QueueSprite(s32 x, s32 y, s32 template, struct QueuedAttributes attributes, s16 priority);
s32 QueueDrawCallback(s32 function, s16 priority);
s32 QueuePlainSprite(s32 x, s32 y, s32 template, s16 priority);
void FlushSpriteQueue(void);
void AddReservedSprite(u16 x, u16 y, u16 *template, u16 addedAttribute2);
void ResetOamBuffer(void);
void ResetQueuedSpriteOam(void);
void ResetReservedSpriteOam(void);
void CopyOamBuffer(void);
void CopyQueuedSpriteOam(void);
void CopyReservedSpriteOam(void);

/* graphics/sprite_animation.c */
void QueueAnimationSprite(s32 flags, s32 x, s32 y, s32 frame, s32 priority, s32 transformSlot, u64 attributes,
                          u16 taskNumber);
void RunTransformedSpriteAnimation(s32 index, s32 step);
s32 InitSpriteAnimation(s32 index, s16 *script, void **frameTable, s32 priority, s32 transformSlot);
s32 CreateSpriteAnimationAt(s32 index, s16 *script, void **frameTable, s32 priority);
s32 CreateSpriteAnimationInRange(s16 *script, void **frameTable, s32 priority, s32 transformSlot, s32 first,
                                 s32 last);
s32 CreateTransformedSpriteAnimation(s16 *script, void **frameTable, s32 priority, s32 transformSlot);
s32 CreateUntransformedSpriteAnimationInRange(s16 *script, void **frameTable, s32 priority, s32 first,
                                              s32 last);
s32 CreateSpriteAnimation(s16 *script, void **frameTable, s32 priority);
void EndSpriteAnimation(s32 index);
void FreeSpriteAnimation(s32 index);
void ResetSpriteAnimations(void);
void UpdateTransformedSpriteAnimations(void);
void DrawTransformedSpriteAnimations(void);
void SetSpriteAnimationPosition(s32 index, s32 x, s32 y);
void SetSpriteAnimationOffset(s32 index, s32 x, s32 y);
void GetSpriteAnimationScreenPosition(s32 index, s16 *x, s16 *y);
void GetSpriteAnimationPosition(s32 index, s16 *x, s16 *y);
void GetSpriteAnimationOffset(s32 index, s16 *x, s16 *y);
s32 GetSpriteAnimationSignal(s32 index);
s32 TakeSpriteAnimationSignal(s32 index);
u8 GetSpriteAnimationPriority(s32 index);
float ReturnZeroFloat(void);
u32 GetSpriteAnimationTransformSlot(int index);
void ResetSpriteTransformSlots(void);
s32 AllocateSpriteTransformSlot(void);
void FreeSpriteTransformSlot(s16 slot);
void UpdateSpriteAnimationMatrix(s16 index);
s32 CreateSpriteAnimationFromSet(void **set, s16 animationNumber, s16 priority);
s16 InitSpriteAnimationFromSet(s16 index, void **set, s32 animationNumber, s8 priority);
void RunSpriteAnimation(s32 index, s32 step);
void DrawSpriteAnimations(void);
void UpdateSpriteAnimations(void);

/* graphics/sprite_queue_2.c */
s32 ResetSpriteQueue(void);
s32 TakeNextQueuedSprite(void);
s16 InsertInSpriteQueue(struct SpriteQueueEntry *entry, s16 priority);

/* graphics/cursor.c */
void DrawBobbingArrow(u16 x, u16 y, u8 arrowType);
void LoadCursorGraphics(void);
void AnimateCursorPalette(void);
void SetCursorPosition(s16 cellX, s16 cellY);
void SetCursorPixelPosition(s16 x, s16 y);
void ResetCursorPixelPosition(void);
void DrawCornerCursor(u8 x, u8 y, u8 width, u8 height);
void Unused_Cursor(void);
void DrawCursorBubble(s16 x, s16 y, s16 cursorType);
void DrawCursorSprite(s16 x, s16 y, s16 cursorType);
void DrawCursorIfAllowed(u16 x, u16 y, u16 cursorType);
void EaseCursorToward(u16 targetX, s16 targetY, u16 *unused, u16 *outX, u16 *outY);
void SlideCursorToward(s16 targetX, s16 targetY, u16 *unused, u16 *outX, u16 *outY);
void DrawMenuCursor(s16 x, s16 y, s16 cursorType);
void DrawMapCursor(s16 cursorType);

/* graphics/map_layers.c */
void FlashThirdPlayerPalette(void);
void SetDayBannerLayers(void);
void SetAttackRangeLayers(void);
void SetMoveRangeLayers(void);
void SetTargetSelectionLayers(void);
void SetDefaultLayers(void);
void SetLayersForBg1Overlay(void);
void SetMenuWindowLayers(void);
void ResetToDefaultLayers(void);

/* graphics/range_expand.c */
void InitRangeExpandAnimation(void);
void FreeRangeExpandCells(void);
void UpdateRangeExpandAnimation(void);
void StartRangeExpandAnimation(void);
void HideAttackRange(void);

/* graphics/screen_wipe.c */
void DrawScreenWipeColumn(u8 column, u16 step, u16 isMirrored);
void InitScreenWipeOut(struct Task *task);
void InitScreenWipeIn(struct Task *task);
void UpdateScreenWipeOut(struct Task *task);
void UpdateScreenWipeIn(struct Task *task);

/* graphics/sprite_picture.c */
s32 LoadSpritePicture(u16 tileNumber, u16 pictureIndex);

/* graphics/number_sprites.c */
void LoadNumberSpriteTiles(s32 baseTile);
void DrawNumberSprites(u16 x, u16 y, u16 number, s16 baseTile);
void DrawNumberSpritesWithSuffix(u16 x, u16 y, u16 number, u16 baseTile);
void DrawNumberSpritesWithBackdrop(u16 x, u16 y, u16 number, u16 baseTile);

/* graphics/screen_util.c */
void LoadCoSpritePalette_ScreenUtil(s32 co, s32 paletteSlot);
void LoadCoSmallFaceSpriteTiles(s32 co, s32 tile);
void LoadCoFaceSpriteTiles(u32 co, u32 tile);
void LoadCoPortraitSpriteTiles(s32 co, s32 picture, u32 tile);
void LoadCenteredCoPortraitSpriteTiles(s32 co, s32 picture, u32 tile);
void LoadCoIconSpriteTiles(s32 co, s32 tile);
void LoadCoIconSpritePalette(s32 paletteSlot);
void ClearTaskUpdateFunctionsByScript(s32 script);
struct Task *FindTaskPointerByScript(s32 script);
void RunTasksByScript(s32 script);
void SetTaskScript(struct Task *task, s32 script);
void EndOtherTasks(s32 script);
void LoadPlayerRankGroupIconTiles(s32 group, s32 tile);
void LoadPlayerRankTitleGroupTiles(s32 group, s32 tile);
void LoadScoreDigitSpriteTiles(s32 tile);
u32 GetDecompressedSize(u32 *compressedData);
void DrawTilemapRect_ScreenUtil(u16 *dest, u16 *tiles, u16 x, u16 y, u16 height, u16 attr);
void LoadCoBgPicture(s32 co, s32 tile, s32 paletteSlot);
u32 ClearBgTile(s32 tile);
void SetVCountHandler(s32 handler);
void SetHBlankHandler(s32 handler);
void SetVCountLine(u32 line);
void ResetBgAffine(void);
void LoadCampaignMissionTitleBgTiles(u16 mission, s32 tile);
void LoadCreditsBgPalette(s32 paletteSlot);
void LoadRankBgTiles(s32 rank, s32 tile);
void CallForEachTaskByScript(s32 script, s32 (*callback)(s32 *));
void SetTaskScriptPosition_ScreenUtil(struct Task *task, s32 command);
struct Task *GetCurrentTask(void);

/* graphics/math_3d.c */
void Unused_Math3d(void);
s32 GetDotProduct(struct Vector3 *first, struct Vector3 *second);
void GetCrossProduct(struct Vector3 *first, struct Vector3 *second, struct Vector3 *cross);
s32 GetCrossProduct2D(s32 firstX, s32 firstY, s32 secondX, s32 secondY);
void InitCube(u16 tileAttribute0, u16 tileAttribute1, u16 tileAttribute2, u16 tileAttribute3,
              u16 tileAttribute4, u16 tileAttribute5, u16 scaleX, u16 scaleY);
void RotateCube(s16 angleX, s32 angleY, s32 angleZ);
void DrawCube(s32 x, s32 y);

/* graphics/dma_copy.c */
void CopyHalfwordsWithDma3(s32 source, s32 destination, u16 count);
void StartDmaTransfer(s32 channel, s32 destination, s32 source, s32 count, s32 control);
void CopyTileRectToVram(s32 tileNumber, s32 source, s32 width, s32 height);
void CopyTileRectToObjVram(s32 tileNumber, s32 source, s32 width, s32 height);
void CopyTilemapRect(s32 destination, s32 source, s32 width, s32 height);

#endif /* GRAPHICS_H */
