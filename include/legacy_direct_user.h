#ifndef GMOCK_POC_LEGACY_DIRECT_USER_H_
#define GMOCK_POC_LEGACY_DIRECT_USER_H_

namespace poc {

// Seam-4 (リンク時すり替え / Link Seam) の実演用:
// 既存 C 関数を直接呼び出す関数。
int ReadLegacyWithOffset(int channel, int offset);

}  // namespace poc

#endif  // GMOCK_POC_LEGACY_DIRECT_USER_H_
