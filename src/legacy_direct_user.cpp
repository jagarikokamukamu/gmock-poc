#include "legacy_direct_user.h"

#include "legacy_c_api.h"

namespace poc {

int ReadLegacyWithOffset(int channel, int offset) {
    return legacy_read_value(channel) + offset;
}

}  // namespace poc
