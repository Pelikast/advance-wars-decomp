#ifndef FOG_H
#define FOG_H

/* Fog of War and vision. */

#include "constants.h"

struct Unit;

/* ---- variables ---- */

extern u16 gActiveVisionLayer;
extern u16 gDisplayVisionLayer;
extern s16 gPlayerOwnerBits[];

/* ---- functions ---- */

/* fog/vision.c */
void FillMapLayer(u8 *layer, u16 fillValue);
void RevealMapExceptHidingPlaces(u8 *visionLayer);
u16 GetPlayerRelation(u16 playerA, u16 playerB);
bool8 HasHumanAlly(u16 player);
s32 HasHumanEnemiesInTwoTeams(s32 a);
void UpdatePlayerVisionFlags(void);
void FillFoggedCellsInDiamond(s16 centerX, s16 centerY, s16 radius, s16 markValue);
void MarkAttackableUnitsInDiamond(s16 centerX, s16 centerY, s16 radius, s16 markValue);
void MarkFoggedCellsInAttackRange(s16 x, s16 y, struct Unit *unit);

/* fog/vision_2.c */
u8 IsCellVisibleToPlayer(u8 player, u8 x, u8 y);
void AddVisionInDiamond(s16 centerX, s16 centerY, s16 radius, u8 *visionLayer, u8 amount, u8 player);
void AddVisionForPlayer(s16 x, s16 y, s16 radius, s16 player, u8 amount);
void AddUnitVision(u8 unitIndex, s8 delta);
void AddPlayerVision(u16 player);
void RebuildVisionMaps(void);

#endif /* FOG_H */
