#ifndef GMOCK_POC_FAST_CLIENT_H_
#define GMOCK_POC_FAST_CLIENT_H_

namespace poc {

// Seam-2: テンプレート + DI（virtual による動的ディスパッチコストを避けたい場合）
template <typename ServiceT>
int ExecuteFast(ServiceT& service, int x) {
    return service.Compute(x) * 2;
}

// プロダクション用の具象実装（非仮想関数、設定値 factor_ を保持）
class FastServiceImpl {
 public:
    explicit FastServiceImpl(int factor = 10) : factor_(factor) {}

    int Compute(int input) const {
        return input + factor_;
    }

 private:
    int factor_;
};

}  // namespace poc

#endif  // GMOCK_POC_FAST_CLIENT_H_
