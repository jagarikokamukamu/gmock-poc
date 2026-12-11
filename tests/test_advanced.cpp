#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "mocks/mock_service.h"
#include "service_client.h"

using ::testing::_;
using ::testing::AllOf;
using ::testing::Field;
using ::testing::Ge;
using ::testing::InSequence;
using ::testing::Invoke;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrEq;

namespace poc {
namespace {

// 応用 1: ON_CALL（デフォルト動作の定義）と EXPECT_CALL（呼び出し検証）の使い分け
// NiceMock + ON_CALL を SetUp() に置いておくと、各テストは検証したい事柄だけを書ける。
class AdvancedServiceTest : public ::testing::Test {
 protected:
    void SetUp() override {
        ON_CALL(mock_service_, Compute(_)).WillByDefault(Return(10));
        ON_CALL(mock_service_, Send(_)).WillByDefault(Return(true));
    }

    NiceMock<MockService> mock_service_;
};

TEST_F(AdvancedServiceTest, OnCallProvidesDefaultBehaviorWithoutMandatingCall) {
    ServiceClient client(mock_service_);

    // EXPECT_CALL を書かなくても ON_CALL のデフォルト戻り値 (10) が返る
    EXPECT_EQ(client.RunBasic(1), 10);
}

TEST_F(AdvancedServiceTest, ExpectCallOverridesOnCallWhenVerifyingSpecificCase) {
    ServiceClient client(mock_service_);

    // 特定のテストケースだけ動作を上書きしつつ、呼び出し回数も検証する
    EXPECT_CALL(mock_service_, Compute(5)).WillOnce(Return(50));

    EXPECT_EQ(client.RunBasic(5), 50);
}

// 応用 2: Matcher（構造体のフィールド検証や範囲検証）
TEST_F(AdvancedServiceTest, MatchersValidateStructFieldsAndRanges) {
    ServiceClient client(mock_service_);

    EXPECT_CALL(
        mock_service_,
        Send(AllOf(Field(&Request::id, 7), Field(&Request::value, Ge(100)))))
        .WillOnce(Return(true));

    const Request req{7, 250};
    EXPECT_TRUE(client.SendWithRetry(req, 1));
}

// 応用 3: InSequence（呼び出し順序の厳密な検証）
TEST_F(AdvancedServiceTest, InSequenceVerifiesExactCallOrder) {
    ServiceClient client(mock_service_);

    {
        InSequence seq;
        EXPECT_CALL(mock_service_, Init());
        EXPECT_CALL(mock_service_, Compute(3)).WillOnce(Return(30));
        EXPECT_CALL(mock_service_, Log(StrEq("done")));
    }

    EXPECT_EQ(client.RunOrderedWorkflow(3), 30);
}

// 応用 4: Invoke（コールバック実行などカスタム動作の記述）
TEST_F(AdvancedServiceTest, InvokeTriggersCallbackWithComputedResult) {
    ServiceClient client(mock_service_);

    EXPECT_CALL(mock_service_, ProcessAsync(4, _))
        .WillOnce(Invoke([](int input, std::function<void(int)> cb) {
            cb(input * 10);
        }));

    EXPECT_EQ(client.RunWithCallback(4), 40);
}

}  // namespace
}  // namespace poc
