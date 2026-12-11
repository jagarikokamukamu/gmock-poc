#ifndef GMOCK_POC_MOCK_SERVICE_H_
#define GMOCK_POC_MOCK_SERVICE_H_

#include <gmock/gmock.h>

#include "service_interface.h"

namespace poc {

// ヘッダオンリーモック:
// .cpp を作らずヘッダだけで完結させることで、Makefile への追加記述を不要にする。
class MockService : public IService {
 public:
    MOCK_METHOD(void, Init, (), (override));
    MOCK_METHOD(int, Compute, (int input), (override));
    MOCK_METHOD(bool, ReadPtr, (int* out_value), (override));
    MOCK_METHOD(bool, ReadRef, (int& out_value), (override));
    MOCK_METHOD(bool, Send, (const Request& req), (override));
    MOCK_METHOD(void, Log, (const char* message), (override));
    MOCK_METHOD(void, ProcessAsync, (int input, std::function<void(int)> callback), (override));
};

}  // namespace poc

#endif  // GMOCK_POC_MOCK_SERVICE_H_
