#ifndef GMOCK_POC_LEGACY_WRAPPER_H_
#define GMOCK_POC_LEGACY_WRAPPER_H_

namespace poc {

// Seam-3: 既存 C グローバル関数をモック化するための薄いラッパーインターフェース
class ILegacyApi {
 public:
    virtual ~ILegacyApi() = default;
    virtual int ReadValue(int channel) = 0;
};

// プロダクション実装: C 関数を 1 行呼ぶだけ
class RealLegacyApi : public ILegacyApi {
 public:
    int ReadValue(int channel) override;
};

// ラッパー経由で既存 C 関数を利用するクライアント（スケール係数 scale_ を保持）
class LegacyClient {
 public:
    LegacyClient(ILegacyApi& api, int scale);
    int GetScaledValue(int channel) const;

 private:
    ILegacyApi& api_;
    int scale_;
};

}  // namespace poc

#endif  // GMOCK_POC_LEGACY_WRAPPER_H_
