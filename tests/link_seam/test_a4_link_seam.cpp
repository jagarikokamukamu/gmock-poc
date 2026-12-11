#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "legacy_direct_user.h"
#include "link_seam/fake_legacy_c_api.h"

using ::testing::Return;

namespace poc {
namespace link_seam {
namespace {

// A-4: リンク時すり替え（Link Seam）
// プロダクション側の自由関数 ReadLegacyWithOffset() を変更せず、実行時コストゼロでテスト可能。
// 一方でリンク対象の差し替え設定とグローバル状態の管理（TearDown でのリセット）が必要になる。
class DesignA4LinkSeamTest : public ::testing::Test {
 protected:
    void SetUp() override { g_active_mock = &mock_; }
    void TearDown() override { g_active_mock = nullptr; }

    FakeLegacyCApiMock mock_;
};

TEST_F(DesignA4LinkSeamTest, ReplacesLegacyCFunctionAtLinkTime) {
    EXPECT_CALL(mock_, legacy_read_value(2)).WillOnce(Return(77));

    EXPECT_EQ(ReadLegacyWithOffset(2, 3), 80);
}

}  // namespace
}  // namespace link_seam
}  // namespace poc
