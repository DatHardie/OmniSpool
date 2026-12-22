#ifndef OSD_VAULT_H
#define OSD_VAULT_H

#include "../session/OsdSecrets.h"

namespace osd {

// libsodium and the NVS partition
Secrets::Hooks vaultHooks(osc::HmacSha256 hmac);

} // namespace osd

#endif // OSD_VAULT_H
