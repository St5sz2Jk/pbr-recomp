// Pokemon that need a mod which is off now: the game has no data for them. They are taken out of the storage and the battle passes when a
// save is loaded, and go back into the copy that is written to the save file, as they were. So they are there again with the mod.
#include ".unsorted/8015D390.hpp"
#include ".unsorted/800559D4.hpp"
#include ".unsorted/8038F1CC.hpp"
#include "ds/pokemon.hpp"
#include <stddef.h>
#include <string.h>

enum { SAVES = 4, BOXED = 540, PASSES = 6, PLACES = BOXED + PASSES * MAX_PARTY_SIZE };
struct Strange { Unk80058EA0_1FC mon; bool used; }; // of a box only the first part counts
static Strange sStrange[SAVES][PLACES];

template <typename T> static u32 rows(const T &table) { // the tables begin with the pointer to their data
    const DataTableHeader *data = *reinterpret_cast<DataTableHeader *const *>(&table);
    return data ? data->rowCount : 0;
}
static u32 value(BoxPokemon *mon, u32 what) { return BoxPokemon_GetValue(mon, what, NULL); }
static bool isEmpty(const Unk80058EA0_1FC_00 *mon) {
    for (u32 i = 0; i < sizeof(*mon); i++) if (mon->_00[i]) return false;
    return true;
}
static bool isStrange(Unk80058EA0_1FC_00 *place) {
    if (isEmpty(place)) return false;
    BoxPokemon *mon = place->boxMon();
    if (value(mon, MON_DATA_CHECKSUM_FAILED)) return false; // the game knows what to do with it
    const u32 species = value(mon, MON_DATA_SPECIES);
    if (!species) return false;
    if (species > SPECIES_ARCEUS) return true;
    for (int i = 0; i < 4; i++) if (value(mon, MON_DATA_MOVE1 + i) >= rows(lbl_8063CE34.moveData)) return true;
    return value(mon, MON_DATA_HELD_ITEM) >= rows(lbl_8063CE34.itemData) || value(mon, MON_DATA_ABILITY) >= rows(lbl_8063CE34._20);
}
static Unk8015F6E0 *saveOf(Unk80058EA0 *records) { return reinterpret_cast<Unk8015F6E0 *>(reinterpret_cast<u8 *>(records) - offsetof(Unk8015F6E0, _134d8)); }

void pbr_hideStrange(Unk80058EA0 *records, int slot) {
    Unk8015F6E0 *save = saveOf(records);
    int count = 0;
    for (int i = 0; i < PLACES; i++) {
        Strange &kept = sStrange[slot][i];
        if (i < BOXED) {
            if (!isStrange(&save->_005f8[i])) continue;
            kept.mon._00 = save->_005f8[i];
            memset(&save->_005f8[i], 0, sizeof(save->_005f8[i]));
        } else {
            Unk80058EA0_1FC *mon = &records[(i - BOXED) / MAX_PARTY_SIZE]._1fc[(i - BOXED) % MAX_PARTY_SIZE];
            if (!mon->_8a_7 || !isStrange(&mon->_00)) continue;
            kept.mon = *mon;
            memset(mon, 0, sizeof(*mon));
        }
        kept.used = true;
        count++;
    }
    if (count) OSReport("[save] %d Pokemon need a mod that is off. They stay in the save file, but not in the game\n", count);
}

void pbr_showStrange(Unk80058EA0 *records, int slot) { // records: of the copy for the save file
    Unk8015F6E0 *save = saveOf(records);
    if (!save->_0_31) { // the save was erased
        memset(sStrange[slot], 0, sizeof(sStrange[slot]));
        return;
    }
    for (int i = 0; i < PLACES; i++) {
        const Strange &kept = sStrange[slot][i];
        if (!kept.used) continue;
        if (i < BOXED) {
            int to = i;
            if (!isEmpty(&save->_005f8[to])) for (to = BOXED - 1; to >= 0; to--) if (!sStrange[slot][to].used && isEmpty(&save->_005f8[to])) break; // the last free place
            if (to >= 0) save->_005f8[to] = kept.mon._00;
            else OSReport("[save] no free place for a Pokemon that needs a mod\n");
        } else {
            Unk80058EA0_1FC *mon = &records[(i - BOXED) / MAX_PARTY_SIZE]._1fc[(i - BOXED) % MAX_PARTY_SIZE];
            if (!mon->_8a_7) *mon = kept.mon;
        }
    }
}
