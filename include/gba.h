#ifndef GUARD_GBA_H
#define GUARD_GBA_H

#include "global.h"

/* ---- memory ---- */
#define EWRAM 0x02000000
#define IWRAM 0x03000000
#define PALETTE_RAM 0x05000000
#define BG_PALETTE ((u16 *)0x05000000)
#define OBJ_PALETTE ((u16 *)0x05000200)
#define VRAM 0x06000000
#define OBJ_VRAM 0x06010000
#define OAM 0x07000000
#define SAVE_MEMORY 0x0E000000

/* ---- display ---- */
#define DISPLAY_WIDTH 240
#define DISPLAY_HEIGHT 160
#define REG_DISPCNT (*(vu16 *)0x04000000)
#define REG_DISPSTAT (*(vu16 *)0x04000004)
#define REG_VCOUNT (*(vu16 *)0x04000006)
#define REG_BG0CNT (*(vu16 *)0x04000008)
#define REG_BG1CNT (*(vu16 *)0x0400000A)
#define REG_BG2CNT (*(vu16 *)0x0400000C)
#define REG_BG3CNT (*(vu16 *)0x0400000E)
#define REG_BG0HOFS (*(vu16 *)0x04000010)
#define REG_BG0VOFS (*(vu16 *)0x04000012)
#define REG_BG1HOFS (*(vu16 *)0x04000014)
#define REG_BG1VOFS (*(vu16 *)0x04000016)
#define REG_BG2HOFS (*(vu16 *)0x04000018)
#define REG_BG2VOFS (*(vu16 *)0x0400001A)
#define REG_BG3HOFS (*(vu16 *)0x0400001C)
#define REG_BG3VOFS (*(vu16 *)0x0400001E)
#define REG_BG2PA (*(vu16 *)0x04000020)
#define REG_BG2PB (*(vu16 *)0x04000022)
#define REG_BG2PC (*(vu16 *)0x04000024)
#define REG_BG2PD (*(vu16 *)0x04000026)
#define REG_BG2X (*(vu32 *)0x04000028)
#define REG_BG2Y (*(vu32 *)0x0400002C)
#define REG_BG3PA (*(vu16 *)0x04000030)
#define REG_BG3PB (*(vu16 *)0x04000032)
#define REG_BG3PC (*(vu16 *)0x04000034)
#define REG_BG3PD (*(vu16 *)0x04000036)
#define REG_BG3X (*(vu32 *)0x04000038)
#define REG_BG3Y (*(vu32 *)0x0400003C)
#define REG_WIN0H (*(vu16 *)0x04000040)
#define REG_WIN1H (*(vu16 *)0x04000042)
#define REG_WIN0V (*(vu16 *)0x04000044)
#define REG_WIN1V (*(vu16 *)0x04000046)
#define REG_WININ (*(vu16 *)0x04000048)
#define REG_WINOUT (*(vu16 *)0x0400004A)
#define REG_MOSAIC (*(vu16 *)0x0400004C)
#define REG_BLDCNT (*(vu16 *)0x04000050)
#define REG_BLDALPHA (*(vu16 *)0x04000052)
#define REG_BLDY (*(vu16 *)0x04000054)

/* ---- sound ---- */
#define REG_SOUND1CNT_L (*(vu16 *)0x04000060)
#define REG_SOUND1CNT_H (*(vu16 *)0x04000062)
#define REG_SOUND1CNT_X (*(vu16 *)0x04000064)
#define REG_SOUND2CNT_L (*(vu16 *)0x04000068)
#define REG_SOUND2CNT_H (*(vu16 *)0x0400006C)
#define REG_SOUND3CNT_L (*(vu16 *)0x04000070)
#define REG_SOUND3CNT_H (*(vu16 *)0x04000072)
#define REG_SOUND3CNT_X (*(vu16 *)0x04000074)
#define REG_SOUND4CNT_L (*(vu16 *)0x04000078)
#define REG_SOUND4CNT_H (*(vu16 *)0x0400007C)
#define REG_SOUNDCNT_L (*(vu16 *)0x04000080)
#define REG_SOUNDCNT_H (*(vu16 *)0x04000082)
#define REG_SOUNDCNT_X (*(vu16 *)0x04000084)
#define REG_SOUNDBIAS (*(vu16 *)0x04000088)
#define REG_WAVE_RAM ((vu32 *)0x04000090)
#define REG_FIFO_A (*(vu32 *)0x040000A0)
#define REG_FIFO_B (*(vu32 *)0x040000A4)

/* ---- DMA: registers are source, destination, control ---- */
#define REG_DMA0 ((vu32 *)0x040000B0)
#define REG_DMA1 ((vu32 *)0x040000BC)
#define REG_DMA2 ((vu32 *)0x040000C8)
#define REG_DMA3 ((vu32 *)0x040000D4)
#define DMA_ENABLE 0x80000000
#define DMA_32BIT 0x04000000
#define DMA_SRC_FIXED 0x01000000

/* ---- timers ---- */
#define REG_TM0CNT (*(vu32 *)0x04000100)
#define REG_TM1CNT (*(vu32 *)0x04000104)
#define REG_TM2CNT (*(vu32 *)0x04000108)
#define REG_TM3CNT (*(vu32 *)0x0400010C)

/* ---- link cable ---- */
#define REG_SIODATA32 (*(vu32 *)0x04000120)
#define REG_SIOMULTI(player) (((vu16 *)0x04000120)[player])
#define REG_SIOCNT (*(vu16 *)0x04000128)
#define REG_SIOMLT_SEND (*(vu16 *)0x0400012A)
#define REG_RCNT (*(vu16 *)0x04000134)

/* ---- keys: bits are 0 when a key is down ---- */
#define REG_KEYINPUT (*(vu16 *)0x04000130)
#define REG_KEYCNT (*(vu16 *)0x04000132)
#define KEY_A 0x0001
#define KEY_B 0x0002
#define KEY_SELECT 0x0004
#define KEY_START 0x0008
#define KEY_RIGHT 0x0010
#define KEY_LEFT 0x0020
#define KEY_UP 0x0040
#define KEY_DOWN 0x0080
#define KEY_R 0x0100
#define KEY_L 0x0200
#define KEY_ANY 0x03FF

/* ---- interrupts and system ---- */
#define REG_IE (*(vu16 *)0x04000200)
#define REG_IF (*(vu16 *)0x04000202)
#define REG_WAITCNT (*(vu16 *)0x04000204)
#define REG_IME (*(vu16 *)0x04000208)
#define IRQ_VBLANK 0x0001
#define IRQ_HBLANK 0x0002
#define IRQ_VCOUNT 0x0004
#define IRQ_TIMER0 0x0008
#define IRQ_TIMER1 0x0010
#define IRQ_TIMER2 0x0020
#define IRQ_TIMER3 0x0040
#define IRQ_SERIAL 0x0080
#define IRQ_DMA0 0x0100
#define IRQ_DMA1 0x0200
#define IRQ_DMA2 0x0400
#define IRQ_DMA3 0x0800
#define IRQ_KEYPAD 0x1000
#define IRQ_GAMEPAK 0x2000

#endif /* GUARD_GBA_H */
