// The console's network: there is none. TODO the online modes, if anybody wants them.
#include ".unsorted/802ED204.hpp"
extern "C" {
s32 NCDSetNwc24Permission(BOOL) { return NCD_RESULT_SUCCESS; }
NCDErr NCDGetLinkStatus() { return NCD_ERR_FAILED; } // the game then shows its own error message
NCDErr NCDGetCurrentIfConfig(NCDIfConfig *) { return NCD_ERR_NO_PROFILE; }
NCDErr NCDGetCurrentIpConfig(NCDIpConfig *) { return NCD_ERR_NO_PROFILE; }
s32 NCDiGetEnabledConfigList(u32 *, u32 *, u32 *) { return NCD_ERR_FAILED; }
NCDErr NCDiGetWirelessMacAddress(u8 *) { return NCD_ERR_FAILED; }
NCDErr NCDLockWirelessDriver() { return NCD_ERR_FAILED; }
NCDErr NCDUnlockWirelessDriver(s32) { return NCD_ERR_FAILED; }
}
