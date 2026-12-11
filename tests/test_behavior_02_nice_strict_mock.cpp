#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "mocks/mock_service.h"
#include "service_client.h"

using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

namespace poc {
namespace {

// Behavior-2: NiceMock — テスト関心外の呼び出し（例: Init()）に対する警告を抑制する
TEST(Behavior02NiceStrictMock, NiceMockIgnoresUninterestingCalls) {
    NiceMock<MockService> mock_service;
    ServiceClient client(mock_service);

    // Init() に対する EXPECT_CALL を書かなくても警告が出ない
    EXPECT_CALL(mock_service, Compute(10)).WillOnce(Return(99));

    EXPECT_EQ(client.RunBasic(10), 99);
}

// Behavior-2: StrictMock — 予期しない呼び出しを即座にテスト失敗とする
TEST(Behavior02NiceStrictMock, StrictMockRequiresAllCallsToBeExpected) {
    StrictMock<MockService> mock_service;
    ServiceClient client(mock_service);

    // StrictMock では Init() の呼び出しも明示的に期待しないとテスト失敗になる
    EXPECT_CALL(mock_service, Init()).Times(1);
    EXPECT_CALL(mock_service, Compute(10)).WillOnce(Return(99));

    EXPECT_EQ(client.RunBasic(10), 99);
}

}  // namespace
}  // namespace poc
