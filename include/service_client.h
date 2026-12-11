#ifndef GMOCK_POC_SERVICE_CLIENT_H_
#define GMOCK_POC_SERVICE_CLIENT_H_

#include "service_interface.h"

namespace poc {

// IService をコンストラクタ注入 (DI) で受け取るテスト対象クラス。
class ServiceClient {
 public:
    explicit ServiceClient(IService& service, int fallback = -1);

    // A-1 / B-2: 未初期化なら Init() を 1 度だけ呼び、Compute() の結果を返す
    int RunBasic(int x);

    // B-1: ポインタ Out 引数で値を取得する（失敗時は fallback_）
    int FetchWithPtr();

    // B-1: 参照 Out 引数で値を取得する（失敗時は fallback_）
    int FetchWithRef();

    // B-3: 最大 max_attempts 回リトライして Send() する
    bool SendWithRetry(const Request& req, int max_attempts);

    // 応用編 (InSequence): Init -> Compute -> Log の順で実行する
    int RunOrderedWorkflow(int x);

    // 応用編 (Invoke): 非同期コールバックの結果を受け取って返す
    int RunWithCallback(int x);

 private:
    IService& service_;
    int fallback_;
    bool initialized_;
};

// IService& を引数で受け取る自由関数の例
int ComputeWithOffset(IService& service, int x, int offset);

}  // namespace poc

#endif  // GMOCK_POC_SERVICE_CLIENT_H_
