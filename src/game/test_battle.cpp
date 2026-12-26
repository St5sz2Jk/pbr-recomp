// For tests of battles: TEAM0="388:44,29" makes every Pokemon of the first team number 388 with the moves 44 and 29, TEAM1 the
// same for the other team. "0:44" keeps the Pokemon and changes only the moves; "388:44;25:85" gives the Pokemon in turn.
#include "ds/pokemon.hpp"
#include <stdlib.h>
#include <string.h>
extern "C" int printf(const char *, ...);
extern "C" char *getenv(const char *);
void pbr_testTeam(int side, BoxPokemon *mon) {
    if (getenv("SLOW")) printf("[team] %d: species %u moves %u %u %u %u ability %u item %u\n", side, BoxPokemon_GetValue(mon, MON_DATA_SPECIES, NULL), BoxPokemon_GetValue(mon, MON_DATA_MOVE1, NULL), BoxPokemon_GetValue(mon, (MON_DATA_MOVE1 + 1), NULL), BoxPokemon_GetValue(mon, (MON_DATA_MOVE1 + 2), NULL), BoxPokemon_GetValue(mon, (MON_DATA_MOVE1 + 3), NULL), BoxPokemon_GetValue(mon, MON_DATA_ABILITY, NULL), BoxPokemon_GetValue(mon, 6, NULL));
    const char *text = getenv(side ? "TEAM1" : "TEAM0");
    if (!text || side > 1) return;
    static int turn[2];
    int all = 1;
    for (const char *c = text; *c; c++) all += *c == ';';
    for (int skip = turn[side]++ % all; skip; text++) skip -= *text == ';';
    char *end;
    u16 species = strtol(text, &end, 10);
    if (species) BoxPokemon_SetValue(mon, MON_DATA_SPECIES, &species);
    u8 pp = 30;
    for (u32 i = 0; i < 4; i++) {
        u16 move = 0;
        if (!*end || (*end == ';' && !i)) break; // only the species
        if (*end == ':' || *end == ',') move = strtol(end + 1, &end, 10);
        BoxPokemon_SetValue(mon, MON_DATA_MOVE1 + i, &move);
        BoxPokemon_SetValue(mon, MON_DATA_MOVE1_PP + i, &pp);
    }
}
