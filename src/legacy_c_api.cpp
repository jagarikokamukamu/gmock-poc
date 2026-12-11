#include "legacy_c_api.h"

// プロダクション側の既存 C 関数実装（実務ではハードウェアレジスタ読み取りや OS API 呼び出し等）
extern "C" int legacy_read_value(int channel) {
    return channel * 100;
}
