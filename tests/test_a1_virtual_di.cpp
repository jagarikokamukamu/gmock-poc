#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "mocks/mock_service.h"
#include "service_client.h"

using ::testing::Return;

namespace poc {
namespace {

// A-1 (クラス): コンストラクタで IService& を注入する例
TEST(DesignA1VirtualDI, InitializesOnceAndComputesValues) {
    MockService mock_service;
    ServiceClient client(mock_service);

    // 2 回呼び出しても Init() は初回のみ呼ばれる
    EXPECT_CALL(mock_service, Init()).Times(1);
    EXPECT_CALL(mock_service, Compute(7)).WillOnce(Return(42));
    EXPECT_CALL(mock_service, Compute(8)).WillOnce(Return(48));

    EXPECT_EQ(client.RunBasic(7), 42);
    EXPECT_EQ(client.RunBasic(8), 48);
}

// A-1 (自由関数): 関数引数で IService& を注入する例
TEST(DesignA1VirtualDI, FreeFunctionAcceptsInterfaceByReference) {
    MockService mock_service;

    EXPECT_CALL(mock_service, Compute(7)).WillOnce(Return(42));

    EXPECT_EQ(ComputeWithOffset(mock_service, 7, 3), 45);
}

}  // namespace
}  // namespace poc
