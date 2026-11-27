#pragma once
#include <cstdint>
// Where the game's character roster lives in guest memory, and how big it is. Starts as the retail tables;
// roster_init moves them to a bigger block once mods\characters\roster.txt lists new characters.
extern "C" uint32_t R_NORM, R_ALT, R_ORD, R_T, R_N18;
// The stage list (stock: 0x481AF0, 7 x 65 B), moved to a 24-record block when mods\\Stages\\stages.txt adds stages.
extern "C" uint32_t S_TBL, S_N;
extern "C" int roster_ready;
void roster_init(X86Context& ctx, uint8_t* base);
void unlock_all(uint8_t* base);
#define roster_ensure_at(fn) do { if (!roster_ready) roster_init(ctx, base); unlock_all(base); } while (0)
