#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "fast_client.h"

using ::testing::Return;

namespace poc {
namespace {

// Seam-2: テンプレート + DI（継承なしのモッククラス）
// 基底クラスを持たないため、MOCK_METHOD に (override) は付けない。
class MockFastService {
 public:
    MOCK_METHOD(int, Compute, (int input));
};

TEST(Seam02TemplateDI, DoublesComputedValueWithoutVirtualOverhead) {
    MockFastService mock_service;

    EXPECT_CALL(mock_service, Compute(5)).WillOnce(Return(15));

    EXPECT_EQ(ExecuteFast(mock_service, 5), 30);
}

}  // namespace
}  // namespace poc
