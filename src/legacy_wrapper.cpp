#include "legacy_wrapper.h"

#include "legacy_c_api.h"

namespace poc {

int RealLegacyApi::ReadValue(int channel) {
    return legacy_read_value(channel);
}

LegacyClient::LegacyClient(ILegacyApi& api, int scale) : api_(api), scale_(scale) {}

int LegacyClient::GetScaledValue(int channel) const {
    return api_.ReadValue(channel) * scale_;
}

}  // namespace poc
