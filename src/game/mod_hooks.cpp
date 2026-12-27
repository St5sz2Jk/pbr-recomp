// Places in the game that mods with program code can use, see src/pc/mod_api.h
struct Unk80058EA0_1FC;
static int (*sRentalTeam)(int pass, void *team);
static int sChanged[6];
extern "C" void pbr_on_rental_team(int (*made)(int pass, void *team)) { sRentalTeam = made; }
// The game has just made the team of a rental pass from its files
void pbr_rentalTeam(int pass, Unk80058EA0_1FC *team) { sChanged[pass] = sRentalTeam ? sRentalTeam(pass, team) : 0; }
int pbr_rentalTeamChanged(int pass) { return sChanged[pass]; }
struct Unk80058EA0;
static void (*sPasses)(int kind, void *records, int saveSlot);
extern "C" void pbr_on_passes(void (*f)(int kind, void *records, int saveSlot)) { sPasses = f; }
void pbr_hideStrange(Unk80058EA0 *records, int saveSlot); // storage_guard.cpp
void pbr_showStrange(Unk80058EA0 *records, int saveSlot);
void pbr_passes(int kind, Unk80058EA0 *records, int saveSlot) {
    if (kind == 0) pbr_hideStrange(records, saveSlot);
    if (sPasses) sPasses(kind, records, saveSlot);
    if (kind == 1) pbr_showStrange(records, saveSlot);
}
