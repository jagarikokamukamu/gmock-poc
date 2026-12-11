#include <iostream>

#include "fast_client.h"
#include "legacy_direct_user.h"
#include "legacy_wrapper.h"

int main() {
    poc::FastServiceImpl fast_service(10);
    std::cout << "ExecuteFast(fast_service, 5) = "
              << poc::ExecuteFast(fast_service, 5) << "\n";

    poc::RealLegacyApi real_legacy;
    poc::LegacyClient legacy_client(real_legacy, 2);
    std::cout << "LegacyClient::GetScaledValue(3) = "
              << legacy_client.GetScaledValue(3) << "\n";

    std::cout << "ReadLegacyWithOffset(3, 5) = "
              << poc::ReadLegacyWithOffset(3, 5) << "\n";

    return 0;
}
