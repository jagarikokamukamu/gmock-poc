#ifndef GMOCK_POC_MOCK_LEGACY_API_H_
#define GMOCK_POC_MOCK_LEGACY_API_H_

#include <gmock/gmock.h>

#include "legacy_wrapper.h"

namespace poc {

// Seam-3: 薄いラッパーインターフェースに対するヘッダオンリーモック
class MockLegacyApi : public ILegacyApi {
 public:
    MOCK_METHOD(int, ReadValue, (int channel), (override));
};

}  // namespace poc

#endif  // GMOCK_POC_MOCK_LEGACY_API_H_
