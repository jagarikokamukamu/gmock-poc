#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "legacy_wrapper.h"
#include "mocks/mock_legacy_api.h"

using ::testing::Return;

namespace poc {
namespace {

// Seam-3: 薄いラッパークラス化（既存 C グローバル関数を DI 可能な形にラップする）
TEST(Seam03ThinWrapper, ScalesValueReturnedByWrappedCApi) {
    MockLegacyApi mock_api;
    LegacyClient client(mock_api, 2);

    EXPECT_CALL(mock_api, ReadValue(3)).WillOnce(Return(50));

    EXPECT_EQ(client.GetScaledValue(3), 100);
}

}  // namespace
}  // namespace poc
