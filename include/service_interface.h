#ifndef GMOCK_POC_SERVICE_INTERFACE_H_
#define GMOCK_POC_SERVICE_INTERFACE_H_

#include <functional>

namespace poc {

struct Request {
    int id;
    int value;
};

// Seam-1 (仮想関数 + DI) の基本となるインターフェースクラス。
// 仮想デストラクタを必ず定義すること。
class IService {
 public:
    virtual ~IService() = default;

    virtual void Init() = 0;
    virtual int Compute(int input) = 0;
    virtual bool ReadPtr(int* out_value) = 0;
    virtual bool ReadRef(int& out_value) = 0;
    virtual bool Send(const Request& req) = 0;
    virtual void Log(const char* message) = 0;
    virtual void ProcessAsync(int input, std::function<void(int)> callback) = 0;
};

}  // namespace poc

#endif  // GMOCK_POC_SERVICE_INTERFACE_H_
