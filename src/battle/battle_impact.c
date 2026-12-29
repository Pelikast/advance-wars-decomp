/*
 * Battle animation impacts: applying an impact to a figure of one side,
 * updating the remaining HP of the figures and creating the impact sprite.
 */

#include "system.h"
#include "battle.h"

extern u16 gBattleFigureDamagedFlags[];

#define BATTLE_SIDE_HP_HALFWORD \
    5                       /* the HP of a side is halfword 5 of the 8 that make its row in gBattleSides */
#define NO_MORE_IMPACT 0xFF /* sentinel of the impact table meaning there is no further impact */

/*
 * An impact lands on one figure of one side: counts the impact, lowers the displayed HP
 * by one if the figure is damaged but survives, and creates the impact sprite when the
 * sprite task of the figure is still active.
 */
void ApplyBattleFigureImpact(u16 side, s16 figure)
{
    s32 sideIndex;
    u16 sideCopy;
    u16 figureIndex;
    u16 damaged;
    s16 spriteTask;
    u8 *figures;
    struct BattleFigure *figurePtr;
    s32 sideOffset;
    u16 *sideHp;

    sideIndex = side;
    sideCopy = sideIndex;
    figureIndex = figure;
    figures = (u8 *)gBattleFigures;
    figurePtr = (struct BattleFigure *)((figureIndex * sizeof(struct BattleFigure))
                                        + (sideIndex * sizeof(struct BattleSideFigures)) + figures);
    spriteTask = figurePtr->spriteTask;
    if (spriteTask != -1 && IsTaskActive(spriteTask))
    {
        gBattleImpacts[sideIndex].nextImpact += 1;
        damaged = gBattleFigureDamagedFlags[(figurePtr->hpBefore * 2) + figurePtr->hpAfter];
        if (damaged == 1)
        {
            sideHp = (u16 *)gBattleSides;
            sideOffset = sideIndex * sizeof(struct BattleSide);
            sideHp += BATTLE_SIDE_HP_HALFWORD;
            *(u16 *)((u8 *)sideHp + sideOffset) -= 1;
            gBattleHpNumberDirty[sideIndex] = damaged;
            figurePtr->hpBefore = figurePtr->hpAfter;
        }
        CreateBattleImpactSprite(sideCopy, figureIndex);
    }
}

/*
 * Applies the impact to a figure of one side. On the last impact of the side, the losses
 * of all the other figures, and of the main figure if it is down to its last HP point,
 * are applied first. Then the impact sprite is created.
 */
void ApplyBattleMainFigureImpact(u16 side, u16 figure)
{
    u16 i;
    u16 loss;
    u16 sum;
    s32 sideOffset;
    u16 *sideHp;
    u16 *hpEntry;

    gBattleImpacts[side].nextImpact++;
    sum = 0;
    if (figure != gBattleMainFigure[side])
    {
        sum = (u16)(gBattleFigures[side].figures[figure].hpBefore
                    - gBattleFigures[side].figures[figure].hpAfter);
        gBattleFigures[side].figures[figure].hpBefore -= sum;
    }
    if (gBattleImpacts[side].struckFigures[gBattleImpacts[side].nextImpact + 1] == NO_MORE_IMPACT)
    {
        for (i = 0; i <= 4; i++)
        {
            if (i != gBattleMainFigure[side])
            {
                loss =
                    (u16)(gBattleFigures[side].figures[i].hpBefore - gBattleFigures[side].figures[i].hpAfter);
                gBattleFigures[side].figures[i].hpBefore -= loss;
                sum = (u16)(sum + loss);
            }
            else if (gBattleFigures[side].figures[i].hpAfter == 1)
            {
                loss =
                    (u16)(gBattleFigures[side].figures[i].hpBefore - gBattleFigures[side].figures[i].hpAfter);
                gBattleFigures[side].figures[i].hpBefore -= loss;
                sum = (u16)(sum + loss);
            }
        }
    }
    if (sum != 0)
    {
        sideHp = (u16 *)gBattleSides;
        sideOffset = side * sizeof(struct BattleSide);
        sideHp += BATTLE_SIDE_HP_HALFWORD;
        hpEntry = (u16 *)((u8 *)sideHp + sideOffset);
        if (*hpEntry != 0)
        {
            *hpEntry -= sum;
        }
    }
    gBattleHpNumberDirty[side] = 1;
    CreateBattleImpactSprite(side, figure);
}
