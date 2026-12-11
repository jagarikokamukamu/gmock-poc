#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "mocks/mock_service.h"
#include "service_client.h"

using ::testing::_;
using ::testing::Return;

namespace poc {
namespace {

// Behavior-3: 連続呼び出し・状態遷移（.WillOnce(...) のチェーンによるリトライ検証）
TEST(Behavior03StateTransition, SucceedsOnSecondAttemptAfterInitialFailure) {
    MockService mock_service;
    ServiceClient client(mock_service);

    // 1回目: false（失敗）、2回目: true（成功）
    EXPECT_CALL(mock_service, Send(_))
        .WillOnce(Return(false))
        .WillOnce(Return(true));

    const Request req{1, 100};
    EXPECT_TRUE(client.SendWithRetry(req, 3));
}

TEST(Behavior03StateTransition, FailsWhenAllAttemptsFail) {
    MockService mock_service;
    ServiceClient client(mock_service);

    EXPECT_CALL(mock_service, Send(_))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(false));

    const Request req{1, 100};
    EXPECT_FALSE(client.SendWithRetry(req, 3));
}

}  // namespace
}  // namespace poc
