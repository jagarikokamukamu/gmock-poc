#include "link_seam/fake_legacy_c_api.h"

#include "legacy_c_api.h"

namespace poc {
namespace link_seam {

// Seam-4 (リンク時すり替え) のためのグローバルモックポインタ。
// テスト終了時 (TearDown) に必ず nullptr へリセットする。
FakeLegacyCApiMock* g_active_mock = nullptr;

}  // namespace link_seam
}  // namespace poc

// プロダクション側の src/legacy_c_api.cpp と同じシンボル名でリンク時にすり替える
extern "C" int legacy_read_value(int channel) {
    if (poc::link_seam::g_active_mock != nullptr) {
        return poc::link_seam::g_active_mock->legacy_read_value(channel);
    }
    return -1;
}
