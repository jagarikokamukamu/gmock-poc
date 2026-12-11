#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "mocks/mock_service.h"
#include "service_client.h"

using ::testing::_;
using ::testing::DoAll;
using ::testing::Return;
using ::testing::SetArgPointee;
using ::testing::SetArgReferee;

namespace poc {
namespace {

// Behavior-1: Out 引数（ポインタ）を SetArgPointee<N> で書き換える
TEST(Behavior01OutArgs, SetsPointerOutArgument) {
    MockService mock_service;
    ServiceClient client(mock_service, -1);

    EXPECT_CALL(mock_service, ReadPtr(_))
        .WillOnce(DoAll(SetArgPointee<0>(123), Return(true)));

    EXPECT_EQ(client.FetchWithPtr(), 123);
}

TEST(Behavior01OutArgs, ReturnsFallbackWhenPointerReadFails) {
    MockService mock_service;
    ServiceClient client(mock_service, -1);

    EXPECT_CALL(mock_service, ReadPtr(_)).WillOnce(Return(false));

    EXPECT_EQ(client.FetchWithPtr(), -1);
}

// Behavior-1: Out 引数（参照）を SetArgReferee<N> で書き換える
TEST(Behavior01OutArgs, SetsReferenceOutArgument) {
    MockService mock_service;
    ServiceClient client(mock_service, -1);

    EXPECT_CALL(mock_service, ReadRef(_))
        .WillOnce(DoAll(SetArgReferee<0>(456), Return(true)));

    EXPECT_EQ(client.FetchWithRef(), 456);
}

}  // namespace
}  // namespace poc
