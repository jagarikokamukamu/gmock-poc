#ifndef GMOCK_POC_FAKE_LEGACY_C_API_H_
#define GMOCK_POC_FAKE_LEGACY_C_API_H_

#include <gmock/gmock.h>

namespace poc {
namespace link_seam {

class FakeLegacyCApiMock {
 public:
    MOCK_METHOD(int, legacy_read_value, (int channel));
};

extern FakeLegacyCApiMock* g_active_mock;

}  // namespace link_seam
}  // namespace poc

#endif  // GMOCK_POC_FAKE_LEGACY_C_API_H_
