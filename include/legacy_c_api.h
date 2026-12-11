#ifndef GMOCK_POC_LEGACY_C_API_H_
#define GMOCK_POC_LEGACY_C_API_H_

#ifdef __cplusplus
extern "C" {
#endif

// 変更不可の既存 C グローバル関数（HAL や OS API などを想定）
int legacy_read_value(int channel);

#ifdef __cplusplus
}
#endif

#endif  // GMOCK_POC_LEGACY_C_API_H_
