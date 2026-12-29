/*
 * Weather: map palettes and tiles for clear, snow and rain, random weather changes, and the
 * snowflake and raindrop particles drawn over the map.
 */

#include "system.h"
#include "map.h"
#include "unit.h"
#include "turn.h"
#include "editor.h"
#include "versus.h"
#include "ai.h"
#include "title.h"
#include "sound.h"

#define WEATHER_PARTICLE_COUNT 32

enum
{
    WEATHER_CLEAR = 0,
    WEATHER_SNOW = 1,
    WEATHER_RAIN = 2
};

enum
{
    WEATHER_MODE_NONE = 0,
    WEATHER_MODE_RANDOM = 1,
    WEATHER_MODE_FIXED = 2,
    WEATHER_MODE_CHOSEN = 3
};

struct WeatherPaletteAndSound
{
    s32 palette;
    s16 sound;
    u16 filler;
};

/* One snowflake or raindrop: 8.8 fixed point position, per-frame movement and graphic index. */
struct WeatherParticle
{
    u16 x;
    u16 y;
    u16 dx;
    u16 dy;
    u16 tileIndex;
    u16 filler;
};

extern struct WeatherPaletteAndSound gWeatherPalettesAndSounds[];
extern u8 gWeatherChangeScript[];
extern struct WeatherParticle gSnowflakes[WEATHER_PARTICLE_COUNT];
extern struct WeatherParticle gRaindrops[WEATHER_PARTICLE_COUNT];
extern u8 gSnowflakeTiles[];
extern u8 gRaindropTiles[];
extern u16 gSnowflakeSprite[];
extern u16 gRaindropSprites[][4];
extern u16 gWeatherParticleTypes[];

extern u8 gWeatherTurnCounts[];

/* VRAM destinations and sizes for the map and weather graphics. */
#define VRAM_MAP_TILE_GFX         0x060106C0
#define VRAM_SNOW_TILE_GFX        0x060114C0
#define VRAM_RAIN_TILE_GFX        0x06011520
#define MAP_TILE_GFX_SIZE         0xE00
#define WEATHER_PARTICLE_GFX_SIZE 0x60
#define WEATHER_PALETTE_SIZE      0x100

/* Snowflakes and raindrops: 12 bytes each, 16 types, half drawn per frame. */
#define WEATHER_PARTICLE_SIZE       12
#define WEATHER_PARTICLE_TYPE_COUNT 16
#define WEATHER_PARTICLES_PER_FRAME 16
#define WEATHER_COORD_MASK          0xFF

/*
 * Loads the map tiles, using the snow version when the weather is snow, and the map palette for
 * the weather: clear, snow or rain.
 */
void LoadWeatherGraphics(s32 weatherArg)
{
    u8 *sourceTiles;
    u16 weather;

    weather = weatherArg;
    sourceTiles = &gPropertyPictureTiles;
    if (weather == WEATHER_SNOW)
        sourceTiles = &gPropertyPictureTiles + MAP_TILE_GFX_SIZE;
    CopyMemory(sourceTiles, VRAM_MAP_TILE_GFX, MAP_TILE_GFX_SIZE);
    LoadPalette(gWeatherPalettesAndSounds[weather].palette, 0, WEATHER_PALETTE_SIZE);
}

/*
 * Weather change script step: makes the weather kept by the task the current weather and loads
 * its graphics.
 */
void ApplyWeatherFromTask(struct Task *task)
{
    struct GameState *state = &gGameState;
    u16 weather;

    weather = *(u16 *)&task->work.weatherChange.weather;
    state->weather = (u8)weather;
    LoadWeatherGraphics(state->weather);
}

/* Weather change script step: plays the sound effect of the weather kept by the task. */
void PlayWeatherSoundFromTask(struct Task *task)
{
    PlaySoundEffect(gWeatherPalettesAndSounds[task->work.weatherChange.weather].sound);
}

/*
 * Adds 1 to the weather turn count of the player in turn and returns 1 if all other players still
 * in play have the same count, meaning a full round has passed.
 */
bool8 AdvanceWeatherTurnCount(void)
{
    u8 i;
    u8 turnCount = ++gWeatherState.turnCounts[gActivePlayer];

    for (i = 1;
         i < 5 && (i == gActivePlayer || !IsPlayerInGame(i) || turnCount == gWeatherState.turnCounts[i]); i++)
        ;
    if (i < 5)
        return 0;
    return 1;
}

/* Sets the weather turn count of every player to 0 and resets the first byte of the weather weatherState. */
void ResetWeatherTurnCounts(void)
{
    u8 *turnCounts;
    u8 i;
    u8 zero;
    s8 *weatherState;

    i = 1;
    turnCounts = &gWeatherTurnCounts;
    zero = 0;
    do
    {
        if (IsPlayerInGame(i))
        {
            (*(volatile u16 *)&gActivePlayer);
        }
        *(u8 *)(i + (u32)turnCounts) = zero;
        weatherState = &gWeatherState.unk00;
        i += 1;
    } while ((u32)i <= 4U);
    *weatherState = 0x1E;
}

/* Resets the weather turn counts if the weather is not clear and differs from the current one. */
void ResetWeatherTurnCountsIfChanged(u8 weather)
{
    if (weather != 0)
    {
        struct GameState *state = &gGameState;

        if (state->weather != weather)
            ResetWeatherTurnCounts();
    }
}

/*
 * Resets the weather turn counts and starts the task that changes the weather to the given one
 * (clear, snow or rain).
 */
void StartWeatherChange(u8 weather)
{
    struct Task *task;

    ResetWeatherTurnCounts();
    gWeatherState.unk00 = 0x32;
    task = CreateTask(&gWeatherChangeScript, 0);
    task->work.weatherChange.weather = (s16)weather;
}

/*
 * Returns the weather for the next turn: random snow or rain if allowed, the same weather while it
 * lasts, or the chosen default weather after a full round.
 */
s32 ChooseNextWeather(void)
{
    s32 nextWeather = gGameState.weather;

    switch (nextWeather)
    {
    default:
        nextWeather = WEATHER_CLEAR;
    case WEATHER_CLEAR:
        if (gGameState.weatherMode == WEATHER_MODE_RANDOM)
        {
            if ((u8)RollPercentChance(gWeatherState.snowChance))
                nextWeather = WEATHER_SNOW;
            else if ((u8)RollPercentChance(gWeatherState.rainChance))
                nextWeather = WEATHER_RAIN;
        }
        break;
    case WEATHER_SNOW:
    case WEATHER_RAIN:
        if (gGameState.weatherMode == WEATHER_MODE_FIXED)
            return nextWeather;
        if (nextWeather == gGameState.defaultWeather && gGameState.weatherMode == WEATHER_MODE_CHOSEN)
            return nextWeather;
        if (AdvanceWeatherTurnCount())
            nextWeather = gGameState.defaultWeather;
        break;
    }
    return nextWeather;
}

/*
 * Starts the weather change task if the weather chosen for this turn differs from the current
 * weather, resetting the turn counts when needed.
 */
void StartNextWeather(void)
{
    struct GameState *state = &gGameState;

    ResetWeatherTurnCountsIfChanged(state->nextWeather);
    if (state->weather != state->nextWeather)
    {
        struct Task *task = CreateTask(&gWeatherChangeScript, 0);

        task->work.weatherChange.weather = (s16)state->nextWeather;
    }
}

/* Loads the snow tiles and gives the 32 snowflakes a random position, speed and tile offset. */
void InitSnowflakes(void)
{
    u16 index;
    s16 particleIndex;
    s16 typeIndex;
    s32 adjusted;
    u32 random;
    struct WeatherParticle *particle;
    struct WeatherParticle *particles;

    CopyMemory((s32 *)gSnowflakeTiles, VRAM_SNOW_TILE_GFX, WEATHER_PARTICLE_GFX_SIZE);
    index = 0;
    particles = gSnowflakes;
    do
    {
        random = GetRandomNumber();
        particleIndex = index;
        particle = (struct WeatherParticle *)(particleIndex * WEATHER_PARTICLE_SIZE + (s32)particles);
        particle->x = (u16)((random % 255U) << 8);
        particle->y = (u16)((GetRandomNumber() % 255U) << 8);
        adjusted = particleIndex;
        if (particleIndex < 0)
            adjusted += 0xF;
        typeIndex = (s16)(particleIndex - ((adjusted >> 4) << 4));
        particle->dx = gWeatherParticleTypes[typeIndex * 3];
        particle->dy = gWeatherParticleTypes[typeIndex * 3 + 1];
        particle->tileIndex = gWeatherParticleTypes[typeIndex * 3 + 2];
        index = particleIndex + 1;
    } while ((s16)(particleIndex + 1) <= WEATHER_PARTICLE_COUNT - 1);
}

/* Moves the 32 snowflakes and draws half of them each frame, relative to the map scroll position. */
void UpdateSnowflakes(void)
{
    s16 i;
    s32 frameParity;

    for (i = 0; i < WEATHER_PARTICLE_COUNT; i++)
    {
        gSnowflakes[i].x += gSnowflakes[i].dx;
        gSnowflakes[i].y += gSnowflakes[i].dy;
    }
    frameParity = gFrameCounter & 1;
    for (i = (u8)frameParity * WEATHER_PARTICLES_PER_FRAME;
         i < frameParity * WEATHER_PARTICLES_PER_FRAME + WEATHER_PARTICLES_PER_FRAME; i++)
    {
        AddReservedSprite(((gSnowflakes[i].x >> 8) - gMap->scrollX) & WEATHER_COORD_MASK,
                          ((gSnowflakes[i].y >> 8) - gMap->scrollY) & WEATHER_COORD_MASK, gSnowflakeSprite,
                          gSnowflakes[i].tileIndex);
    }
}

/*
 * Loads the rain tiles and gives the 32 raindrops a random position, a fast falling speed and a
 * sprite shape.
 */
void InitRaindrops(void)
{
    struct WeatherParticle *particles;
    s16 index;
    s16 typeIndex;
    s32 typeOffset;
    s32 adjusted;
    u32 random;
    u16 nextIndex;
    struct WeatherParticle *particle;

    CopyMemory(&gRaindropTiles, VRAM_RAIN_TILE_GFX, WEATHER_PARTICLE_GFX_SIZE);
    index = 0;
    particles = gRaindrops;
    do
    {
        random = GetRandomNumber();
        particle = (struct WeatherParticle *)(index * WEATHER_PARTICLE_SIZE + (s32)particles);
        particle->x = (u16)((random % 255U) << 8);
        particle->y = (u16)((GetRandomNumber() % 255U) << 8);
        adjusted = index;
        if (index < 0)
            adjusted += 0xF;
        typeIndex = (s16)(index - ((adjusted >> 4) * WEATHER_PARTICLE_TYPE_COUNT));
        typeOffset = typeIndex * 3;
        particle->dx = (u16)(gWeatherParticleTypes[typeOffset] * 3);
        particle->dy = (u16)(gWeatherParticleTypes[typeOffset + 1] * 8);
        particle->tileIndex = gWeatherParticleTypes[typeOffset + 2];
        nextIndex = index + 1;
        index = (s16)nextIndex;
    } while ((s32)(s16)nextIndex <= WEATHER_PARTICLE_COUNT - 1);
}

/* Moves the 32 raindrops and draws half of them each frame, relative to the map scroll position. */
void UpdateRaindrops(void)
{
    s16 i;
    s16 startIndex;

    for (i = 0; i < WEATHER_PARTICLE_COUNT; i++)
    {
        gRaindrops[i].x += gRaindrops[i].dx;
        gRaindrops[i].y += gRaindrops[i].dy;
    }
    startIndex = (gFrameCounter & 1) * WEATHER_PARTICLES_PER_FRAME;
    for (i = startIndex; i < startIndex + WEATHER_PARTICLES_PER_FRAME; i++)
    {
        AddReservedSprite(((gRaindrops[i].x >> 8) - gMap->scrollX) & WEATHER_COORD_MASK,
                          ((gRaindrops[i].y >> 8) - gMap->scrollY) & WEATHER_COORD_MASK,
                          gRaindropSprites[gRaindrops[i].tileIndex], 0);
    }
}

/*
 * Computes the match's snow and rain chances from the COs in play, clears the weather turn counts
 * and prepares the snow and rain particles.
 */
void InitWeather(void)
{
    u8 i;

    gWeatherState.snowChance = 6;
    gWeatherState.rainChance = 6;

    for (i = 1; i <= 4; i++)
    {
        if (gPlayers[i].controller != CONTROLLER_NONE)
        {
            gWeatherState.rainChance--;
            gWeatherState.snowChance--;
            gWeatherState.rainChance += gCoData[gGameState.coPowerRule ? gPlayers[i].co : 1].weather1Chance;
            gWeatherState.snowChance += gCoData[gGameState.coPowerRule ? gPlayers[i].co : 1].weather2Chance;
        }
        gWeatherTurnCounts[i] = 0;
    }

    InitWeatherParticles();
}

/* Prepares the tiles and particles of both snow and rain. */
void InitWeatherParticles(void)
{
    InitSnowflakes();
    InitRaindrops();
}

/*
 * Moves and draws the snowflakes or raindrops according to the current weather; does nothing in
 * clear weather.
 */
void UpdateWeatherParticles(void)
{
    switch (gGameState.weather)
    {
    case WEATHER_CLEAR:
        break;
    case WEATHER_SNOW:
        UpdateSnowflakes();
        break;
    case WEATHER_RAIN:
        UpdateRaindrops();
        break;
    }
}

/* Sets the weather mode to random: snow or rain can start at random. */
void SetWeatherModeRandom(void)
{
    gGameState.weatherMode = WEATHER_MODE_RANDOM;
}

/* Sets the weather mode to fixed: the current snow or rain never ends. */
void SetWeatherModeFixed(void)
{
    gGameState.weatherMode = WEATHER_MODE_FIXED;
}

/* Sets the weather mode to none: weather neither starts at random nor stays fixed. */
void SetWeatherModeNone(void)
{
    gGameState.weatherMode = WEATHER_MODE_NONE;
}
