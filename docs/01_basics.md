# 基本編: 依存の差し替え方式（A-1〜A-4）とテスト記述テクニック（B-1〜B-3）

gmock の基本パターンを、**「A. 依存の差し替え方式（設計の選択）」** と **「B. テスト記述テクニック（gmock の機能）」** に分離してまとめる。  
各パターンは **「概要（仕組み・トレードオフ）」** と **「実装例（プロダクションコード・モック・テストコード）」** の統一構成で記載する。

---

## はじめに: gmock テストの基本構造

どのパターンでも、テストコードの基本構造は共通している。

### モッククラスの定義 (`MOCK_METHOD`)

```cpp
class MockService : public IService {
 public:
    // MOCK_METHOD(戻り値型, 関数名, (引数リスト), (修飾子...));
    MOCK_METHOD(void, Init, (), (override));
    MOCK_METHOD(int, Compute, (int input), (override));
    // const メソッドの場合は (const, override) と書く
};
```

- 基底クラスを継承しない場合（A-2 など）は第 4 引数 `(override)` を省略する。
- 戻り値型や引数型にカンマを含む場合（例: `std::pair<int, int>`）は括弧で囲む（`MOCK_METHOD((std::pair<int, int>), Foo, (), (override))`）。

### テスト関数の 3 ステップ

```cpp
TEST(SuiteName, TestName) {
    // 1. モックとテスト対象を用意する
    MockService mock_service;
    ServiceClient client(mock_service);

    // 2. 期待する呼び出しと、そのときの動作を登録する（実行前に書く）
    EXPECT_CALL(mock_service, Compute(7))  // 引数 7 で Compute が呼ばれることを期待
        .Times(1)                          // 呼び出し回数の期待値
        .WillOnce(Return(42));             // 呼ばれたら 42 を返す

    // 3. テスト対象を実行し、戻り値や状態を検証する
    EXPECT_EQ(client.RunBasic(7), 42);

    // ※ EXPECT_CALL の条件（回数・引数）は、mock_service のデストラクタ実行時に自動検証される
}
```

- `EXPECT_CALL` は**必ずテスト対象を呼び出す前**に書く。
- `.WillOnce(...)` を書いた場合、`.Times(...)` は省略できる（`.WillOnce` の個数が暗黙の期待回数になる）。

---

## A. 依存の差し替え方式（設計の選択）

### A-1: 仮想関数 ＋ DI

#### 概要

- **仕組み**: 依存先を純粋仮想関数のインターフェース（基底クラス）として定義し、利用側へコンストラクタまたは関数引数で注入（DI）する。テスト時は基底クラスを継承したヘッダオンリーモックを差し込む。
- **使いどころ**: 新規に作成する C++ コードの基本形。
- **メリット**: テスト容易性が高い。ヘッダオンリーモックで完結するため Makefile の変更が不要。具象実装を `.cpp` に隠蔽できる。
- **トレードオフ**: インターフェースクラスが増える。`virtual` 呼び出しコストと vtable が発生する。
- **対応コード**: [service_interface.h](../include/service_interface.h), [service_client.h](../include/service_client.h), [mock_service.h](../tests/mocks/mock_service.h), [test_a1_virtual_di.cpp](../tests/test_a1_virtual_di.cpp)

#### 実装例

プロダクションコード（インターフェースとテスト対象）:  
`ServiceClient::RunBasic()` は初回のみ `Init()` を呼んで `Compute()` の結果を返す。`ComputeWithOffset()` は `Compute()` の結果に `offset` を加算して返す。

```cpp
// include/service_interface.h
class IService {
 public:
    virtual ~IService() = default;  // 仮想デストラクタは必須
    virtual void Init() = 0;
    virtual int Compute(int input) = 0;
};

// src/service_client.cpp
int ServiceClient::RunBasic(int x) {
    if (!initialized_) {
        service_.Init();
        initialized_ = true;
    }
    return service_.Compute(x);
}

int ComputeWithOffset(IService& service, int x, int offset) {
    return service.Compute(x) + offset;
}
```

モック定義（ヘッダオンリー）:  
`IService` を継承し、テスト対象から呼ばれる `Init()` と `Compute()` を `MOCK_METHOD` でモック化する。

```cpp
// tests/mocks/mock_service.h
class MockService : public IService {
 public:
    MOCK_METHOD(void, Init, (), (override));
    MOCK_METHOD(int, Compute, (int input), (override));
};
```

テストコード:

```cpp
// tests/test_a1_virtual_di.cpp
// クラス (ServiceClient) のテスト
TEST(DesignA1VirtualDI, InitializesOnceAndComputesValues) {
    MockService mock_service;
    ServiceClient client(mock_service);

    // 2 回 RunBasic() を呼んでも Init() は 1 回しか呼ばれないことを検証
    EXPECT_CALL(mock_service, Init()).Times(1);
    EXPECT_CALL(mock_service, Compute(7)).WillOnce(Return(42));
    EXPECT_CALL(mock_service, Compute(8)).WillOnce(Return(48));

    EXPECT_EQ(client.RunBasic(7), 42);
    EXPECT_EQ(client.RunBasic(8), 48);
}

// 自由関数 (ComputeWithOffset) のテスト
TEST(DesignA1VirtualDI, FreeFunctionAcceptsInterfaceByReference) {
    MockService mock_service;

    EXPECT_CALL(mock_service, Compute(7)).WillOnce(Return(42));

    EXPECT_EQ(ComputeWithOffset(mock_service, 7, 3), 45);
}
```

---

### A-2: テンプレート ＋ DI

#### 概要

- **仕組み**: 依存先の型をテンプレート引数（`ServiceT`）で受け取り、コンパイル時に具象型またはモック型へ解決する。テスト時は基底クラスを継承しないモッククラスを渡す。
- **使いどころ**: 割り込み近傍や高頻度ループなど、`virtual` 呼び出しのオーバーヘッドを避けたい箇所。
- **メリット**: 実行時コストゼロ（インライン展開可能）。基底クラスの継承が不要。Makefile の変更が不要。
- **トレードオフ**: 実装をヘッダに書く必要があり、コンパイル時間・コードサイズが増えやすい。テンプレート由来のコンパイルエラーが読みにくくなる。
- **対応コード**: [fast_client.h](../include/fast_client.h), [test_a2_template_di.cpp](../tests/test_a2_template_di.cpp)

#### 実装例

プロダクションコード（テスト対象）:  
`Compute(int)` を持つ任意の型 `ServiceT` を受け取り、結果を 2 倍して返す。

```cpp
// include/fast_client.h
template <typename ServiceT>
int ExecuteFast(ServiceT& service, int x) {
    return service.Compute(x) * 2;
}
```

モック定義とテストコード:  
基底クラスを継承しないモッククラス `MockFastService` で `Compute()` を定義し、関数テンプレート `ExecuteFast()` の引数に直接渡す。

```cpp
// tests/test_a2_template_di.cpp
// 継承なしモック: 基底クラスがないため (override) は付けない
class MockFastService {
 public:
    MOCK_METHOD(int, Compute, (int input));
};

TEST(DesignA2TemplateDI, DoublesComputedValueWithoutVirtualOverhead) {
    MockFastService mock_service;

    EXPECT_CALL(mock_service, Compute(5)).WillOnce(Return(15));

    // 関数テンプレートの引数にモックをそのまま渡す（型推論で MockFastService が選ばれる）
    EXPECT_EQ(ExecuteFast(mock_service, 5), 30);
}
```

---

### A-3: 薄いラッパークラス化

#### 概要

- **仕組み**: 変更不可の既存 C グローバル関数を 1 行呼ぶだけのインターフェース（`ILegacyApi`）とプロダクション実装（`RealLegacyApi`）を挟み、利用側は A-1 と同じく DI で受け取る。`RealLegacyApi` 自体はロジックを持たない 1 行委譲のため単体テスト対象外とし、利用側をモックでテストする。
- **使いどころ**: 既存 C グローバル関数（HAL、ドライバ API、OS システムコール等）を A-1 と同じ流儀でモック化したいとき。
- **メリット**: Makefile を触らず通常テストに統合できる。同一テストバイナリ内で本物の C 関数とモックを混在できる。
- **トレードオフ**: C 関数を 1 行呼ぶだけのラッパークラスが増える。呼び出し元のプロダクションコードを DI 構造へ変更する必要がある。
- **対応コード**: [legacy_c_api.h](../include/legacy_c_api.h), [legacy_wrapper.h](../include/legacy_wrapper.h), [mock_legacy_api.h](../tests/mocks/mock_legacy_api.h), [test_a3_thin_wrapper.cpp](../tests/test_a3_thin_wrapper.cpp)

#### 実装例

プロダクションコード（ラッパーとテスト対象）:  
`LegacyClient::GetScaledValue()` は `ILegacyApi::ReadValue()` の戻り値に `scale_` を掛けて返す。

```cpp
// include/legacy_wrapper.h
class ILegacyApi {
 public:
    virtual ~ILegacyApi() = default;
    virtual int ReadValue(int channel) = 0;
};

class RealLegacyApi : public ILegacyApi {
 public:
    int ReadValue(int channel) override { return legacy_read_value(channel); }
};

// src/legacy_wrapper.cpp（テスト対象）
int LegacyClient::GetScaledValue(int channel) const {
    return api_.ReadValue(channel) * scale_;
}
```

モック定義とテストコード:  
`ILegacyApi` を継承した `MockLegacyApi` で `ReadValue()` をモック化し、`LegacyClient` に注入してテストする。

```cpp
// tests/mocks/mock_legacy_api.h
class MockLegacyApi : public ILegacyApi {
 public:
    MOCK_METHOD(int, ReadValue, (int channel), (override));
};

// tests/test_a3_thin_wrapper.cpp
TEST(DesignA3ThinWrapper, ScalesValueReturnedByWrappedCApi) {
    MockLegacyApi mock_api;
    LegacyClient client(mock_api, 2);  // scale_ = 2 で初期化

    // C 関数 legacy_read_value(3) の代わりに ReadValue(3) が 50 を返すよう設定
    EXPECT_CALL(mock_api, ReadValue(3)).WillOnce(Return(50));

    // LegacyClient のロジック（50 * 2 = 100）をハードウェアなしで検証できる
    EXPECT_EQ(client.GetScaledValue(3), 100);
}
```

---

### A-4: リンク時すり替え（Link Seam）

#### 概要

- **仕組み**: プロダクション側の C 関数（`src/legacy_c_api.cpp`）と同じシンボル名の `extern "C"` 関数を偽 `.cpp` に定義し、Makefile 側でプロダクションの `.o` を `filter-out` で除外して偽 `.o` をリンクする。偽関数はグローバルポインタ経由で gmock に委譲し、テストフィクスチャの `SetUp()` / `TearDown()` でポインタを設定・リセットする。
- **使いどころ**:
  - HAL・ドライバ・外部 SDK などの下位 C レイヤーを、テスト環境全体で一律に偽物へ差し替えたいとき
  - レガシーコードに 1 行も手を加えず、リファクタリング前の安全網（特性テスト）を先に張りたいとき
  - プロダクションバイナリに `virtual` や DI 用のポインタを一切残したくないとき
- **メリット**: プロダクションコード変更ゼロ。実行時コストゼロ。下位レイヤーをプロジェクト一律で 1 箇所だけ差し替える構成なら Makefile の変更も最小限で済む。
- **トレードオフ**:
  - **テスト単位で個別の `.o` を差し替え始めると Makefile が破綻する**（組み合わせごとに別バイナリが必要になるため、使う場合はレイヤー単位の一律差し替えに限定する）。
  - C 関数からモックへ橋渡しするグローバルポインタ（`g_active_mock`）が必要になり、`TearDown()` でのリセット漏れや並列テストで壊れやすい。
  - 同一テストバイナリ内で本物の C 関数と偽物を混在できない。
- **対応コード**: [legacy_direct_user.h](../include/legacy_direct_user.h), [fake_legacy_c_api.h](../tests/link_seam/fake_legacy_c_api.h), [fake_legacy_c_api.cpp](../tests/link_seam/fake_legacy_c_api.cpp), [test_a4_link_seam.cpp](../tests/link_seam/test_a4_link_seam.cpp)

#### 実装例

プロダクションコード（テスト対象）と偽 C 関数:

```cpp
// src/legacy_direct_user.cpp（テスト対象: 既存 C 関数を直接呼んでいる）
int ReadLegacyWithOffset(int channel, int offset) {
    return legacy_read_value(channel) + offset;
}

// tests/link_seam/fake_legacy_c_api.cpp（リンク時に差し替える偽 C 関数）
extern "C" int legacy_read_value(int channel) {
    if (poc::link_seam::g_active_mock != nullptr) {
        return poc::link_seam::g_active_mock->legacy_read_value(channel);
    }
    return -1;
}
```

テストコード（`TEST_F` フィクスチャでグローバルポインタを管理）:

```cpp
// tests/link_seam/test_a4_link_seam.cpp
class DesignA4LinkSeamTest : public ::testing::Test {
 protected:
    void SetUp() override { g_active_mock = &mock_; }
    void TearDown() override { g_active_mock = nullptr; }  // 次テストへのリーク防止

    FakeLegacyCApiMock mock_;
};

TEST_F(DesignA4LinkSeamTest, ReplacesLegacyCFunctionAtLinkTime) {
    // プロダクション側の ReadLegacyWithOffset() が内部で呼ぶ legacy_read_value(2) を差し替える
    EXPECT_CALL(mock_, legacy_read_value(2)).WillOnce(Return(77));

    EXPECT_EQ(ReadLegacyWithOffset(2, 3), 80);
}
```

---

## B. テスト記述テクニック（gmock の機能）

### B-1: Out 引数（ポインタ / 参照）

#### 概要

- **仕組み**: ポインタ引数の参照先を書き換える `SetArgPointee<N>(値)`、または参照引数を書き換える `SetArgReferee<N>(値)`（`N` は 0 始まりの引数インデックス）を使う。「引数の書き換え」と「戻り値 `Return(true)`」の 2 つのアクションを同時に実行するため、`DoAll(...)` でまとめる（`Return(...)` は必ず `DoAll` の最後に置く）。
- **使いどころ**: 戻り値で成否（`bool` やエラーコード）を返し、ポインタや参照の引数経由で結果値を書き戻す関数。
- **メリット**: C スタイルの Out 引数 API をそのままテストできる。
- **トレードオフ**: 引数インデックス `<N>` の指定がシグネチャ変更に弱い。
- **対応コード**: [test_b1_out_args.cpp](../tests/test_b1_out_args.cpp)

#### 実装例

プロダクションコード（テスト対象）:  
`ReadPtr()` / `ReadRef()` が `true` を返せば書き込まれた `value` を返し、`false` なら `fallback_` を返す。

```cpp
// src/service_client.cpp
int ServiceClient::FetchWithPtr() {
    int value = 0;
    if (!service_.ReadPtr(&value)) {
        return fallback_;
    }
    return value;
}

int ServiceClient::FetchWithRef() {
    int value = 0;
    if (!service_.ReadRef(value)) {
        return fallback_;
    }
    return value;
}
```

テストコード（引数のアドレス自体は問わないため、引数マッチャには `_` を指定する）:

```cpp
// tests/test_b1_out_args.cpp
// 成功ケース（ポインタ Out 引数: bool ReadPtr(int* out_value)）
TEST(TechniqueB1OutArgs, SetsPointerOutArgument) {
    MockService mock_service;
    ServiceClient client(mock_service, -1);  // fallback_ = -1

    // 第 0 引数 (*out_value) に 123 を書き込み、戻り値として true を返す
    EXPECT_CALL(mock_service, ReadPtr(_))
        .WillOnce(DoAll(SetArgPointee<0>(123), Return(true)));

    EXPECT_EQ(client.FetchWithPtr(), 123);
}

// 失敗ケース（戻り値 false なので引数の書き換えは不要）
TEST(TechniqueB1OutArgs, ReturnsFallbackWhenPointerReadFails) {
    MockService mock_service;
    ServiceClient client(mock_service, -1);

    EXPECT_CALL(mock_service, ReadPtr(_)).WillOnce(Return(false));

    EXPECT_EQ(client.FetchWithPtr(), -1);
}

// 成功ケース（参照 Out 引数: bool ReadRef(int& out_value)）
TEST(TechniqueB1OutArgs, SetsReferenceOutArgument) {
    MockService mock_service;
    ServiceClient client(mock_service, -1);

    // 第 0 引数 (out_value) に 456 を代入し、戻り値として true を返す
    EXPECT_CALL(mock_service, ReadRef(_))
        .WillOnce(DoAll(SetArgReferee<0>(456), Return(true)));

    EXPECT_EQ(client.FetchWithRef(), 456);
}
```

---

### B-2: `NiceMock` / `StrictMock`

#### 概要

- **仕組み**: モッククラスを `NiceMock<T>` または `StrictMock<T>` でラップすることで、`EXPECT_CALL` が設定されていないメソッドが呼ばれたときの挙動を切り替える。

| ラッパー             | `EXPECT_CALL` のない呼び出しへの挙動                     | 使いどころ                                                               |
| :------------------- | :------------------------------------------------------- | :----------------------------------------------------------------------- |
| `NiceMock<T>`        | 警告を出さず無視（デフォルト値を返す）                   | 通常の単体テスト（関心事だけに `EXPECT_CALL` を書きたい場合）            |
| 素の `T` (NaggyMock) | 標準出力に `Uninteresting mock function call` 警告を出す | デフォルト                                                               |
| `StrictMock<T>`      | 即座にテスト失敗とする                                   | 意図しない副作用（ハードウェア制御コマンド送信など）を絶対に許さない箇所 |

- **使いどころ**: テストの関心外である初期化関数やログ出力などの呼び出し警告を制御したいとき。
- **トレードオフ**: `NiceMock` はノイズが減る代わりに想定外の呼び出しを見逃しやすい。`StrictMock` は意図しない副作用を確実に検知できる代わりに、内部手順のわずかな変更でテストが壊れやすい。
- **対応コード**: [test_b2_nice_strict_mock.cpp](../tests/test_b2_nice_strict_mock.cpp)

#### 実装例

テスト対象は A-1 で示した `ServiceClient::RunBasic(10)`（内部で `Init()` と `Compute(10)` の 2 つを呼ぶ）。同じ処理でも `NiceMock` と `StrictMock` で記述が変わる。

```cpp
// tests/test_b2_nice_strict_mock.cpp
// NiceMock: テストの関心事である Compute() だけ書けばよい（Init() は警告なしで無視）
TEST(TechniqueB2NiceStrictMock, NiceMockIgnoresUninterestingCalls) {
    NiceMock<MockService> mock_service;
    ServiceClient client(mock_service);

    EXPECT_CALL(mock_service, Compute(10)).WillOnce(Return(99));

    EXPECT_EQ(client.RunBasic(10), 99);
}

// StrictMock: 呼ばれるすべての関数を明示しないと即座にテスト失敗になる
TEST(TechniqueB2NiceStrictMock, StrictMockRequiresAllCallsToBeExpected) {
    StrictMock<MockService> mock_service;
    ServiceClient client(mock_service);

    EXPECT_CALL(mock_service, Init()).Times(1);  // これを書かないと失敗する
    EXPECT_CALL(mock_service, Compute(10)).WillOnce(Return(99));

    EXPECT_EQ(client.RunBasic(10), 99);
}
```

---

### B-3: 連続呼び出し・状態遷移

#### 概要

- **仕組み**: `.WillOnce(...)` をチェーンして呼び出し回数ごとの戻り値やアクションを順番に定義する。チェーンした個数がそのまま暗黙の期待呼び出し回数（`.Times(N)`）になる。最後の状態以降ずっと同じ値を返したい場合は末尾に `.WillRepeatedly(Return(...))` を付ける。
- **使いどころ**: リトライ処理やポーリングなど、「1 回目は失敗、2 回目は成功」といった呼び出し回数ごとの挙動変化を検証したいとき。
- **メリット**: `.WillOnce(...)` をチェーンするだけで状態遷移を直感的に書ける。
- **トレードオフ**: 呼び出し回数に強く依存するため、リトライ回数やポーリング回数の仕様変更でテスト修正が必要になる。
- **対応コード**: [test_b3_state_transition.cpp](../tests/test_b3_state_transition.cpp)

#### 実装例

プロダクションコード（テスト対象）:  
最大 `max_attempts` 回まで `Send()` を呼び、途中で `true` が返ったら即座に `true` で抜ける。

```cpp
// src/service_client.cpp
bool ServiceClient::SendWithRetry(const Request& req, int max_attempts) {
    for (int i = 0; i < max_attempts; ++i) {
        if (service_.Send(req)) {
            return true;
        }
    }
    return false;
}
```

テストコード:

```cpp
// tests/test_b3_state_transition.cpp
// 1 回目失敗 -> 2 回目成功（最大 3 回リトライのうち 2 回目で抜けることも同時に検証）
TEST(TechniqueB3StateTransition, SucceedsOnSecondAttemptAfterInitialFailure) {
    MockService mock_service;
    ServiceClient client(mock_service);

    EXPECT_CALL(mock_service, Send(_))
        .WillOnce(Return(false))  // 1 回目
        .WillOnce(Return(true));  // 2 回目

    const Request req{1, 100};
    EXPECT_TRUE(client.SendWithRetry(req, 3));
}

// 最大回数 (3 回) すべて失敗して false を返すケース
TEST(TechniqueB3StateTransition, FailsWhenAllAttemptsFail) {
    MockService mock_service;
    ServiceClient client(mock_service);

    EXPECT_CALL(mock_service, Send(_))
        .WillOnce(Return(false))
        .WillOnce(Return(false))
        .WillOnce(Return(false));

    const Request req{1, 100};
    EXPECT_FALSE(client.SendWithRetry(req, 3));
}
```
