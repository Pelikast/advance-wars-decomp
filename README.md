# Advance Wars

A matching decompilation of *Advance Wars* (Game Boy Advance, USA).

"Matching" means that the C code in this repository, compiled with the compiler
of the time, gives back the original game byte for byte:

* `advancewars.gba` - `sha1: d0a0a4cfe9b95ac7118f7ef476f014ca0242eb65`

**This repository does not contain the game.** No ROM, graphics, music or text is
included. You need your own copy: the build reads the data from it.

## Status

| | |
|---|---|
| Functions in C | 3,964, in 254 files |
| Pieces of original assembly | 124 (sound mixer, BIOS calls, compiler library, start-up code), read from your ROM |
| Names | every function and variable has a name, found by reading the code; some are best guesses, and their comment says so |
| Structures | shared by all the files; about 100 fields are not understood yet and keep a name such as `unk1C` (their offset). Most of them are only set to 0 |
| Game data | read from your ROM, not split yet: code cannot be moved or resized for now |

## Building

On Linux, or Windows with WSL (Debian/Ubuntu):

1. Install the tools: `sudo apt install build-essential python3 git gcc-arm-none-eabi`
2. From this folder, build [agbcc](https://github.com/pret/agbcc), the compiler, next to it and
   install it here:
   ```sh
   git clone https://github.com/pret/agbcc ../agbcc
   (cd ../agbcc && ./build.sh && ./install.sh ../advance-wars-decomp)
   ```
3. Put your own copy of the game in this folder and name it `baserom.gba`.
4. Run `make -j4`. It must end with `advancewars.gba: OK`.

## Layout

| Folder | Content |
|---|---|
| `src/` | the C code, one folder per theme, one file per subject |
| `include/` | one header per theme: its structures, shared variables and functions |
| `include/constants.h` | unit and terrain types, flags, sounds, game modes |
| `include/task_work.h` | what each kind of task keeps in its work area |
| `include/gba.h` | hardware registers |
| `config/functions.csv` | every piece of code, in ROM order |
| `config/symbols.csv` | every variable and data table used by the code |
| `tools/` | build helpers |

Good places to start reading:

* `src/battle/battle_calculation.c` - weapon choice, damage, luck and counterattack
* `src/unit/unit_supply.c` - resupply and repairs
* `src/ai/ai_targets.c` and `src/ai/ai_move.c` - how the computer player chooses
* `src/editor/editor_wood.c` - how the map editor joins forest tiles

## Reading the code

* Every function has a comment that says what it does. A meaning that could only
  be guessed is marked "probably".
* The game is built on *tasks*: small scripts that run a function every frame.
  `struct Task` and `union TaskWork` describe them.
* `/* needed to match */` marks a line that looks odd but is needed to get the
  same bytes. So do some casts: the original code did not always call a function
  with the same parameter types.

## How it was made

The code was written by AI models working from the machine code, directed by one
person. Each function was accepted only when it compiled to exactly the same bytes
as the original. The meaning of names and structures has not been checked by hand
everywhere: corrections are welcome.

The tools of the [pret](https://github.com/pret) community, agbcc above all, made
this possible.

This is a fan project for research and preservation. It is not affiliated with or
endorsed by Nintendo or Intelligent Systems, who own the original game.
