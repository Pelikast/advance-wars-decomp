#ifndef LINK_H
#define LINK_H

/* Link cable. */

#include "constants.h"
#include "editor.h"

struct DesignMapInfo;
struct LinkPlayerMapInfo;
struct Task;

/* One message of the link queues (0x88 bytes) */
struct LinkMessage
{
    /* 0x00 */ u8 type; /* 0x3F = message waiting in the queue, 0 = free entry */
    /* 0x01 */ u8 sender; /* player number of the sender, 0 to 3 */
    /* 0x02 */ u16 sequenceNumber; /* checked by the receiver, which drops messages out of sequence */
    /* 0x04 */ u16 size; /* bytes used in data: 0x14 for a normal message, 0x80 for a large one */
    /* 0x06 */ u8 data[0x80];
    /* 0x86 */ u8 filler86[2];
};

struct LinkState
{
    /* 0x00 */ u8 linkMode; /* 0 = none, 1 = one cartridge per player, 2 = single cartridge, 3 = design map exchange */
    /* 0x01 */ u8 mode; /* 0 = none, 1 = packets, 2 = shared keys, 3 = transition between modes */
    /* 0x02 */ u16 serialStatus; /* serial control register read at the last serial interrupt */
    /* 0x04 */ u16 step; /* connection step: 0 = not connected, above 4 = data is exchanged, 7 = probably failure */
    /* 0x06 */ s8 localPlayer; /* player number of this console, 0 to 3, -1 = not connected */
    /* 0x07 */ u8 connectedPlayerCount;
    /* 0x08 */ u8 detectedMask; /* one bit per console seen in the last transfer, this one included */
    /* 0x09 */ u8 connectedMask; /* one bit per connected player */
    /* 0x0a */ u8 playerStatus[4]; /* by player, 0 = nothing received yet, set to 1 at the first word received */
    /* 0x0e */ u16 lastReceivedWords[4]; /* by player, 0xFFFF = nothing sent */
    /* 0x16 */ u8 timeoutCounters[4]; /* by player, transfers in a row without data from a connected player */
    /* 0x1a */ u8 updatesSinceInterrupt; /* link error above 60 */
    /* 0x1b */ u8 keyMismatchCount; /* key reads in a row where the consoles were out of step */
    /* 0x1c */ u8 acknowledgedMask; /* players who have the current outgoing message */
    /* 0x1d */ u8 resendTimer; /* 0 to 15; the message is sent again at 0 */
    /* 0x1e */ u8 sendCount; /* times the current message was sent, link error above 60 */
    /* 0x1f */ u8 cableCheckFailures; /* checks in a row where the consoles were not all ready */
    /* 0x20 */ u16 nextSequenceNumber; /* given to the next message put in the outgoing queue */
    /* 0x22 */ u16 currentSequenceNumber; /* number of the message being sent */
    /* 0x24 */ u16 expectedSequenceNumbers[4]; /* by sender, number of the next message to accept */
    /* 0x2c */ u8 unk2C;
    /* 0x2d */ u8 unk2D;
    /* 0x2e */ u16 unk2E;
    /* 0x30 */ u8 filler30[0xFC];
    /* 0x12c */ struct LinkMessage outgoingMessages[32]; /* circular queue */
    /* 0x122c */ struct LinkMessage incomingMessages[16]; /* circular queue */
    /* 0x1aac */ u8 outgoingReadIndex; /* next message to send */
    /* 0x1aad */ u8 outgoingWriteIndex; /* entry for the next message queued */
    /* 0x1aae */ u8 incomingReadIndex; /* next message to take */
    /* 0x1aaf */ u8 incomingWriteIndex; /* entry for the next message received */
    /* 0x1ab0 */ u16 recordedFrameCount; /* probably the frame count when the players were recorded */
    /* 0x1ab2 */ u8 connectedPlayerMask; /* recorded for the link match */
    /* 0x1ab3 */ u8 unk1AB3; /* 0 when not connected; probably the recorded number or mask of connected players */
    /* 0x1ab4 */ s8 recordedLocalPlayer; /* probably localPlayer when the players were recorded, -1 = none */
};

/*
 * State of the link cable menus: message shown, player list, cursor, design map to exchange with its
 * sender, and slide of the map preview.
 */
struct LinkMenuState
{
    /* 0x00 */ u16 message; /* value returned by ShowLinkMessage, given back to it with the next message */
    /* 0x02 */ u16 playerListMode; /* 3 when the map to send is found from its map number; also often read as s16 */
    /* 0x04 */ s16 cursorPosition; /* selected row of the player list, or selected design map slot */
    /* 0x06 */ s16 previousCursorPosition; /* where the cursor comes from, used to animate its move */
    /* 0x08 */ s8 mapSlot; /* design map slot of the sender, 0 to 2; also read as u8 */
    /* 0x09 */ u8 senderPlayer; /* number of the linked player who sends the map, compared with the local player */
    /* 0x0a */ u16 animationCounter; /* progress of the cursor and map preview animations */
    /* 0x0c */ u8 availableSlotCount; /* number of design map slots that can be selected */
    /* 0x0d */ u8 filler0D[1];
    /* 0x0e */ u16 previewSlideOffset; /* offset of the map preview while it slides in or out */
    /* 0x10 */ u8 lastDirection; /* last direction pressed: 0 = none, 1 = left, 2 = right */
};

/*
 * Exchange of the keys between linked consoles (0x214 bytes): phase, queue of the key words received from
 * the four players, current key words and combined keys.
 */
struct LinkKeySync
{
    /* 0x00 */ u16 phase; /* 0 to 7, raised at each resynchronization; keys sent in another phase are ignored */
    /* 0x02 */ u16 unk02; /* 0 after a reset; sent from bit 13 of the outgoing key word */
    /* 0x04 */ u8 writeIndex; /* next set to fill in receivedKeys, 1 after a reset */
    /* 0x05 */ u8 readIndex; /* place of the current set in receivedKeys, 0 after a reset */
    /* 0x06 */ u16 outgoingKeys; /* bits 0-9 = keys held, bits 10-12 = phase, bit 15 = valid; 0x5FFF = no keys, 0x5678 = waiting for the other consoles */
    /* 0x08 */ u16 receivedKeys[64][4]; /* queue of key words, [set][link player], same format as outgoingKeys */
    /* 0x208 */ u16 currentKeys[4]; /* set taken from the queue, by link player; 0xFFFF = none */
    /* 0x210 */ u16 combinedKeys; /* keys of all connected players together, 0xFFFF = not valid */
    /* 0x212 */ u16 allPlayersReady; /* set when all connected players have sent 0x5678 */
};

/*
 * Settings used to open the serial port for link play (0xC bytes): option flags, handshake word, transfer
 * speed and delay between transfers.
 */
struct LinkSettings
{
    /* 0x00 */ s32 flags; /* option bits, copied to gSerialFlags; bits 0xC000 both set = receive state 2 after the handshake */
    /* 0x04 */ u16 handshakeWord; /* sent inverted during the first contact */
    /* 0x06 */ u16 unk06; /* changes with the link mode, set to the same value as transferDelay; 0 is replaced by 0xA when the port is opened */
    /* 0x08 */ u16 transferSpeed; /* only the low 2 bits are used, baud rate bits of the serial control register */
    /* 0x0a */ u16 transferDelay; /* delay between transfers: 0x66 when the link opens, 0x88 or 0x26 in packet mode */
};

/*
 * Action message sent to the other linked consoles (0x14 bytes), with the same layout as struct
 * PendingAction: code, unit, destination, origin, parameters, random state, packed path or weather data,
 * and fuel. The bytes stay unsigned because they hold codes, cells and fuel that are never negative and a
 */
struct LinkActionMessage
{
    /* 0x00 */ u8 code; /* kind of action, such as 7 = unload, 0xC = end of turn; never negative, u8 as in the copy from struct PendingAction */
    /* 0x01 */ u8 unitNumber;
    /* 0x02 */ u8 destinationX; /* map cell */
    /* 0x03 */ u8 destinationY; /* map cell */
    /* 0x04 */ u8 originX; /* map cell */
    /* 0x05 */ u8 originY; /* map cell */
    /* 0x06 */ u8 parameter1; /* meaning depends on the code; u8 as in the copy from struct PendingAction */
    /* 0x07 */ u8 parameter2; /* meaning depends on the code; first byte of gWeatherState for the end of turn */
    /* 0x08 */ s32 randomState; /* state of the random numbers, so that all consoles get the same results */
    /* 0x0c */ u8 pathOrWeather[6]; /* packed movement path; for the end of turn, bytes 1, 2 and 4 to 7 of gWeatherState */
    /* 0x12 */ u8 fuel; /* fuel of the unit, 0 to 127, unsigned like the fuel of struct Unit */
    /* 0x13 */ u8 filler13[1];
};

/*
 * State of the multiboot transfer that sends a program to consoles without a cartridge (0x4C bytes):
 * progress, consoles found, program to send and final handshake.
 */
struct MultiBootState
{
    /* 0x00 */ u32 handshakeValue; /* next value to send in the final handshake; only the low 16 bits are sent */
    /* 0x04 */ u32 expectedReply; /* value that every client must send back in the final handshake */
    /* 0x08 */ u8 filler08[0xC];
    /* 0x14 */ u8 handshakeData; /* handshake byte used by the transfer */
    /* 0x15 */ u8 filler15[1];
    /* 0x16 */ u16 timeoutFrames; /* frames left before giving up */
    /* 0x18 */ u8 state; /* 0 = idle, 1 = first probe, 0xE0 to 0xE8 = final handshake, 0xE9 = complete */
    /* 0x19 */ u8 clientData[3]; /* byte received from each client, consoles 1 to 3; the code reaches it from state with the console number as index */
    /* 0x1c */ u8 paletteData; /* palette setting sent to the clients */
    /* 0x1d */ u8 respondingClients; /* bit mask of the consoles that answer, bits 1 to 3 */
    /* 0x1e */ u8 readyClients; /* bit mask of the consoles ready to receive, bits 1 to 3 */
    /* 0x1f */ u8 filler1F[1];
    /* 0x20 */ u8 filler20[8]; /* not accessed by the functions seen; the BIOS transfer call expects the start and end addresses of the data here */
    /* 0x28 */ void *program; /* program to send, beginning with its cartridge header */
    /* 0x2c */ u8 filler2C[0x1C];
    /* 0x48 */ bool8 isSending; /* a value has been sent through the link port */
    /* 0x49 */ u8 candidateClients; /* bit mask of the consoles being probed */
    /* 0x4a */ u8 probeDelay; /* waiting counter before probing, 15 after a reset */
    /* 0x4b */ u8 serverType; /* way of looking for the clients */
};

/* Short control packet sent over the link cable (4 bytes): packet type, sender and a 16-bit value. */
struct LinkControlPacket
{
    /* 0x00 */ u8 type; /* 0x35 to 0x3E: accept or refuse a player, acknowledge, 0x39 = play the sound of a player, 0x3A = confirm the map information */
    /* 0x01 */ u8 sender; /* local player number of the console that sends the packet */
    /* 0x02 */ u16 value; /* meaning depends on the type, 0 when not used */
};

/* Message sent before a data block */
struct LinkTransferHeader
{
    /* 0x00 */ u8 dataType; /* kind of data sent */
    /* 0x01 */ u8 packetCountHigh; /* number of 128-byte packets, high byte */
    /* 0x02 */ u8 packetCountLow; /* number of 128-byte packets, low byte */
    /* 0x03 */ u8 lastPacketSize; /* bytes used in the last packet */
};

/* The layout depends on the message */
union LinkMessageContent
{
    struct LinkTransferHeader transferHeader;
    u8 bytes[0x80]; /* packet of data, or generic access for the other messages */
};

struct LinkMessageBuffer
{
    /* 0x00 */ union LinkMessageContent content; /* layout depends on the message */
};

/* Block 0: flags of all the linked players combined, copied to the progress flags */
struct LinkSharedMapFlags
{
    /* 0x00 */ u8 mapCategoryFlags[3]; /* bit array */
    /* 0x03 */ u8 unlockedCoFlags[3]; /* bit array, also accessed as gLinkSharedUnlockedCos */
    /* 0x06 */ u8 ownedMapFlags[0x17]; /* bit array, also accessed as gLinkSharedOwnedMaps */
    /* 0x1d */ u8 filler1D[3];
};

/* Blocks 1 to 12: summary of one design map, same layout as struct DesignMapInfo, with the two halfwords that are cleared and copied one by one */
struct LinkDesignMapSummary
{
    /* 0x00 */ u16 unk00; /* 0 when cleared */
    /* 0x02 */ u16 unk02; /* 0 when cleared */
    /* 0x04 */ u8 name[0x11]; /* map name */
    /* 0x15 */ u8 playerCount; /* number of players, 0xFF = empty slot */
    /* 0x16 */ u8 armies[5]; /* probably by player number 1 to 4, like the armies of struct GameState */
    /* 0x1b */ u8 propertyCount; /* probably a property count, 0 when cleared */
    /* 0x1c */ u8 lowestCaptureLimit; /* probably a property count, 0 when cleared */
    /* 0x1d */ u8 filler1D[3];
};

/* The layout depends on the place of the block */
union LinkSharedMapContent
{
    struct LinkSharedMapFlags flags; /* block 0 only */
    struct LinkDesignMapSummary summary; /* blocks 1 to 12, block number = 1 + player * 3 + slot */
    struct DesignMapInfo designMapInfo; /* same blocks, for the copy of a whole summary to gDesignMapInfos */
};

struct LinkSharedMapBlock
{
    /* 0x00 */ union LinkSharedMapContent content; /* flags in block 0, design map summary in the 12 others; the information sent by one player has the same layout with only 3 summaries */
};

/*
 * Packet sent to the other linked consoles to share map information (0x84 bytes): the header of a link
 * packet, then the progress flags of the player and the summaries of three design maps.
 */
struct LinkMapInfoPacket
{
    /* 0x00 */ s8 type; /* packet type, always 0x3B */
    /* 0x01 */ u8 sender; /* number of the player who sends the packet */
    /* 0x02 */ s16 value; /* always 0 in this packet */
    /* 0x04 */ u8 progressFlags[0x20]; /* player progress flags; size deduced from the length of the packet, 4 bytes less than struct ProgressFlags */
    /* 0x24 */ struct DesignMapInfo designMaps[3]; /* summaries of the three design maps of the sender */
};

/* ---- variables ---- */

extern s32 gSerialTransferDone;
extern struct LinkSharedMapBlock gLinkSharedMapInfo[];
extern u8 gLinkSharedUnlockedCos[];
extern u8 gLinkSharedOwnedMaps[];
extern struct LinkControlPacket gLinkControlPacket;
extern u8 gLinkPlayerNames[][13];
extern volatile u16 gLinkSendQueue[];
extern volatile u16 gLinkReceiveQueue[][4];
extern s32 gSerialPlayerNumber;
extern volatile s32 gSerialControlBase;
extern s32 gSerialFlags;
extern s32 gLinkTransferStarted;
extern s32 gLinkReceiveState;
extern s32 gLinkTransferDelayIndex;
extern s32 gInSerialInterrupt;
extern volatile u8 gLinkMapInfoReceivedMask;
extern volatile u16 gLinkReceiveWritePos[];
extern struct LinkSettings *gActiveLinkSettings;
extern struct LinkSettings gLinkSettings;
extern u16 gLinkSendReadPos;
extern u8 gIsLinkMoveStored;
extern u16 gLinkSendWritePos;
extern struct LinkMessageBuffer gLinkMessageBuffer;
extern volatile u8 gLinkSelectableEntries[4];
extern struct LinkActionMessage gLinkActionMessage;
extern volatile u8 gLinkMapInfoConfirmedMask;
extern u8 gLinkMessageAwaitingAck;
extern u8 gAiUnitQueue[];
extern s32 gReverseSort;
extern s32 gLinkTransferDelays[];
extern u8 gMenuSpriteTiles;
extern u8 gUnitStatusBarTiles1;
extern u8 gUnitStatusBarTiles2;
extern u8 gUnitStatusBarTiles3;
extern u8 gMapListCursorTiles;
extern u8 gScreenTitlePanelTilemap;
extern u8 gMarkerBlinkColors[];
extern struct LinkState *gLinkState;
extern struct LinkKeySync *gLinkKeySync;
extern u8 gLinkErrorTask;
extern struct LinkMenuState *gLinkMenuState;
extern u8 *gLinkMessages[16];
extern u8 gMapTransferUnitSpriteTaskScript;
extern u8 gUnitStatusBarStartSprite;
extern u8 gUnitStatusBarEndSprites;
extern s32 gUnitStatusBarRemainingSprites[];
extern s32 gUnitStatusBarLostSprites[];
extern u8 gNextGlobalDestructor;

/* ---- functions ---- */

/* link/link_error.c */
void ResetGameForLinkError(void);
void ShowLinkErrorScreen(void);
void WaitForLinkErrorKey(void);

/* link/link_serial.c */
void InitSerialPort(struct LinkSettings *settings);
void ResetLinkHandshake(void);
s32 UpdateLinkHandshake(void);
void SelectNextLinkTransferDelay(void);
void ChangeLinkDelayOnEmptyWords(u16 firstWord, u16 secondWord, u16 thirdWord, u16 fourthWord);
void StartLinkTransferTimer(s32 ticks);
void HandleLinkTimerInterrupt(void);
void HandleSerialInterrupt(void);

/* link/link.c */
void ResetLinkBuffers(void);
void ResetLinkKeySync(void);
void ClearLinkSharedMapInfo(void);
void InitLinkState(void);
u8 IsLinkCableConnected(void);
u8 IsLinkPlayerConnected(s8 playerNumber);
u8 IsLinkPlayerDetected(s8 playerNumber);
u8 AreAllLinkPlayersReady(void);
s8 GetLocalLinkPlayer(void);
s8 CountDetectedLinkPlayers(void);
s8 CountConnectedLinkPlayers(void);
u16 GetLinkStep(void);
s16 QueueLinkPacket(u16 *packet, u16 length);
s16 ReadLinkPacket(s8 playerNumber, u16 *destination);
s32 SendLinkWord(u16 *word, s32 startTransfer);
s32 ReadLinkWords(s32 player, u16 *words);
void SendLinkPlayerSound(void);
void PlayLinkPlayerSound(u8 player);
void UpdateLink(void);
void MergeLinkMapInfo(s16 playerNumber, struct LinkPlayerMapInfo *info);
void ResyncLinkKeys(void);
void FetchLinkKeys(void);
void UpdateLinkPlayerKeyStates(void);
s32 IsLinkKeySyncActive(void);
s32 ReadLinkKeys(void);
void StopLinkErrorChecks(void);
void StartLinkKeySync(void);
void StartLinkPacketMode(void);
void FadeMusicAndStartLinkPacketMode(void);
void PrepareLinkKeySync(void);
void ResetLinkMapInfoExchange(void);
void *GetNextOutgoingLinkMessage(s32 *size);
void StoreReceivedLinkMessage(struct LinkMessage *message);
void QueueLinkMessage(u8 *message);
void QueueLargeLinkMessage(u8 *message);
s16 ReceiveLinkMessage(u8 *message);
s16 ReceiveLargeLinkMessage(u8 *message);
void DrawLinkErrorCounters(void);

/* link/link_connection.c */
void OpenLink(void);
void WaitForLinkPlayerNumber(void);
s32 UpdateLocalLinkPlayer(void);

/* link/link_2.c */
void StartLinkSession(void);
void SendLinkPlayerName(void);
void SetLinkPlayerControllers(void);
void RecordLinkPlayers(void);
void CloseLink(void);

/* link/link_menu.c */
void DrawLinkMenuBackground(u16 tileOffset);
void SetLinkMenuBlending(void);
void SetLinkMenuWindow(s32 rectIndex);
void LoadLinkMenuGraphics(void);
void InitMultiPakLinkScreen(void);
void InitMapTradeScreen(void);
void InitSinglePakLinkScreen(void);
void DrawLinkPlayerList(struct Task *task);
void StartLinkPlayerList(void);
void EndLinkPlayerList(void);
void LoadLinkScreenTitle(struct Task *task);
void DrawLinkScreenTitle(struct Task *task);
void StartLinkScreenTitle(s32 titleNumber, s32 firstTile, s32 spritePalette);
void EndLinkScreenTitle(void);
void StartMultiPakLinkTitle(void);
void StartSinglePakLinkTitle(void);
void StartMapTradeTitle(void);
void WaitForLinkPreparation(void);
void DrawLinkPlayerStatusTexts(s16 mode);
void DrawLinkPlayerListWindow(void);
u16 ShowLinkMessage(u16 currentMessage, u16 newMessage, u16 printSpeed);
void WaitForLinkPlayers(void);
void PrepareLinkMapInfo(void);
void StartLinkMapInfoExchange(void);
s32 ExchangeLinkMapInfo(void);
s32 ConfirmLinkMapInfo(void);
void ApplyLinkMapInfo(void);
s32 WaitForLinkSync(void);
void CopyLinkMapName(u8 *destination, u8 *source);
s32 WaitForMapTransferSync(void);
void SetMapTransferProgress(struct Task *task);
void StartMapDataReceive(void);
void StartMapDataSend(void);
void DrawMapTransferProgressBar(void);
void ResetMapTransferProgress(void);
void EndMapTransferProgressBar(void);
void InitMapTransferUnitSprite(struct Task *task);
void UpdateMapTransferUnitSprite(struct Task *task);
void SetupMapTransferTestUnits(void);
void StartMapTransferUnitSprite(void);

/* link/link_map_transfer.c */
void EndMapTransferUnitSprite(void);
void StartLinkSpritePaletteFadeFromWhite(struct Task *task);
void UpdateLinkSpritePaletteFade(struct Task *task);
void StartLinkScreenFadeToWhite(struct Task *task);
void UpdateLinkScreenFade(struct Task *task);
void StartLinkScreenFadeFromWhite(struct Task *task);
void ShowMapTransferCompleteMessage(void);
void ShowMapSavingMessage(void);
void SaveReceivedDesignMap(struct Task *task);
void ShowNoMapReceiverMessage(void);
void CountLinkPlayersDesignMaps(void);
void SetMapTransferSourceFromMapNumber(void);
void CheckDesignMapChosen(void);
void ShowLinkMessage11(void);
void SendPlayerLeftPacket(void);
void StopPlayerLeftPackets(void);
void ClearLinkSendQueueAndShowMessage(void);
void ResetLinkIfFailed(void);
void OpenMapSenderSelection(void);
void ConfirmMapSenderSelection(void);
void MoveMapSenderCursor(void);
void DrawMapSenderCursor(s32 offset);
void InitMapSenderCursor(void);
void UpdateMapSenderCursor(void);
void StartMapSenderCursor(void);
void EndMapSenderCursor(void);
void StartMapTransfer(void);
void ShowDesignMapSelectionMessage(void);
void StartMapPreviewSlideIn(void);
void UpdateMapPreviewSlideIn(void);
void StartMapPreviewSlideOut(void);
void UpdateMapPreviewSlideOut(void);
void DrawSelectedDesignMapPreview(void);
void MoveDesignMapSelection(void);
void DrawDesignMapSelection(void);
void SetMapPreviewWindow(void);
void InitDesignMapSelection(void);
void UpdateDesignMapSelection(void);
void StartDesignMapSelection(void);
void EndDesignMapSelection(void);
void ConfirmDesignMapSelection(void);
void ClearLinkScreenBackgrounds(void);
void EndLinkScreenTasks(void);

/* link/single_pak_link.c */
void InitSinglePakLink(struct Task *task);
void UpdateSinglePakLink(struct Task *task);

/* link/link_transfer.c */
void SendLinkFrameCounter(void);
void SendLinkTransferHeader(void);
void SendLinkTransferPackets(void);
void ResetLinkForTransferReceive(void);
s32 ReceiveLinkTransferHeader(void);
void ReceiveLinkTransferPackets(void);
s32 StartLinkDataSend(u8 *source, u32 size, s32 progressCallback, u8 dataType);
void StartLinkDataReceive(u8 *destination, s32 progressCallback);
void StartMultiPakLinkScreen(void);
u32 IsMultiPakLinkScreenActive(void);
void StartMapTradeScreen(void);
u32 IsMapTradeScreenActive(void);
void StartSinglePakLinkScreen(void);
u32 IsSinglePakLinkScreenActive(void);
void ReopenMultiPakLinkScreen(void);

/* link/link_turn.c */
void UpdateRemotePlayerTurn(void);
void WaitForRemoteAction(void);
void ExecuteRemoteAction(void);
void PackMoveDirections(u8 *directions, u8 *packed);
void UnpackMoveDirections(u8 *packed, u8 *directions);
void StoreMoveInLinkAction(void);
void SendLinkUnloadAction(u8 unitNumber, u8 actionParameter1, u8 actionParameter2);
void SendLinkEndTurnAction(s32 value);
void SendLinkUnitAction(s32 actionCode, u8 unitNumber, s32 actionParameter1, s32 actionParameter2);
void UpdateViewDuringRemoteTurn(void);

/* link/ai_steps.c */
s32 IsLinkMoveStored(void);
void QueueUnitsForCapture(void);

/* link/multiboot.c */
void ResetMultiBootState(struct MultiBootState *state);
s32 UpdateMultiBoot(struct MultiBootState *sender);
s32 SendMultiBootData(struct MultiBootState *state, u16 message);
void StartMultiBootProbe(struct MultiBootState *state);
void StartMultiBootTransfer(struct MultiBootState *state, u8 *data, u32 size, u8 paletteColor,
                            s8 paletteSpeed);
s32 IsMultiBootComplete(struct MultiBootState *state);
s32 UpdateMultiBootHandshake(struct MultiBootState *link);

/* link/multiboot_wait.c */
void WaitMultiBootSendDone(void);

/* written in assembly, or part of the compiler library */
void MultiBootWaitCycles(s32);

#endif /* LINK_H */
