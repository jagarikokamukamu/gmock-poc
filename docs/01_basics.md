# 基本編: 依存の差し替え方式（Seam-1〜4）とモックの振る舞い定義（Behavior-1〜3）

gmock の基本パターンを、**「Seam: 依存の差し替え方式」** と **「Behavior: モックの振る舞い定義」** に分離してまとめています。  
各パターンは **「実装例（プロダクションコード → モックの作成 → テストコード）」** と **「まとめ（使いどころ・トレードオフ）」** の順で解説します。

---

## はじめに: gmock テストの基本構造

### プロダクションコード・gtest・gmock の役割

C++ には実行時にリフレクションやモンキーパッチで関数を自動差し替えする仕組みがないため、単体テストは `main()` を除いたプロダクションコード・テストコード・gtest / gmock を 1 つのテスト用実行ファイルにリンクして実行します。

| 要素 | 役割 |
| :--- | :--- |
| **プロダクションコード** | 検証対象となる本来の実装 |
| **GoogleTest (gtest)** | テストの定義・実行・結果判定（アサーション）。単体でも利用可能 |
| **GoogleMock (gmock)** | モックの作成・振る舞い定義・呼び出し検証（依存先の自動差し替えは行わない） |

- 外部依存を持たない純粋なロジック（計算・データ変換など）は、プロダクションコードをそのまま gtest でテストできます（gmock 不要）。
- 外部依存を切り離してテストしたい場合は、コンパイル時またはリンク時に依存先をモックへ差し替えられる構造を用意する必要があります（→ `Seam-1`〜`Seam-4`）。
- gmock の呼び出し検証は、モックオブジェクトのデストラクタ実行時に行われます。

以降のパターンでは、共通して次のモック定義とテスト構造を使用します。

### モッククラスの定義 (`MOCK_METHOD`)

```cpp
class MockService : public IService {
 public:
    // MOCK_METHOD(戻り値型, 関数名, (引数リスト), (修飾子...));
    MOCK_METHOD(void, Init, (), (override));
    MOCK_METHOD(int, Compute, (int input), (override));
    // const メソッドの場合は (const, override) と書きます
};
```

- 基底クラスを継承しない場合（Seam-2 など）は第 4 引数 `(override)` を省略します。
- 戻り値型や引数型にカンマを含む場合（例: `std::pair<int, int>`）は括弧で囲みます（`MOCK_METHOD((std::pair<int, int>), Foo, (), (override))`）。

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

    // ※ EXPECT_CALL の条件（回数・引数）は、mock_service のデストラクタ実行時に自動検証されます
}
```

- `EXPECT_CALL` は**必ずテスト対象を呼び出す前**に書きます。
- `.WillOnce(...)` を書いた場合、`.Times(...)` は省略できます（`.WillOnce` の個数が暗黙の期待回数になります）。

---

## Seam: 依存の差し替え方式（設計の選択）

テスト対象のコードが内部で呼び出している外部モジュール・ハードウェア処理・既存 C 関数などを **依存先** と呼びます。この章では、単体テスト時にその依存先を実物からモックへ差し替えられるようにするための設計パターンを 4 つ紹介します。

### Seam-1: 仮想関数 ＋ DI

まず、もっとも基本的な使い方について解説します。

#### 実装例

##### 1. プロダクションコード

ここでは、処理の枠組みだけを定めた抽象基底クラス `IService` と、それを利用するクラス `ServiceClient`・自由関数 `ComputeWithOffset` の 3 つを扱います。

- `IService`: 初期化を行う `Init()` と、数値を受け取って計算結果を返す `Compute(int)` の 2 つを純粋仮想関数として持つ基底クラスです。具体的な処理は継承先のクラスが実装します。

  ```cpp
  // include/service_interface.h
  class IService {
  public:
      virtual ~IService() = default;  // 基底クラスポインタ経由での破棄に備え、仮想デストラクタを定義する
      virtual void Init() = 0;
      virtual int Compute(int input) = 0;
  };
  ```

- `ServiceClient`: コンストラクタで `IService` の参照を受け取ってメンバ変数 `service_` に保持します。`RunBasic(int x)` は、初回呼び出し時だけ `service_.Init()` を実行し、その後 `service_.Compute(x)` の結果を返します（2 回目以降は `initialized_` が `true` になっているため `Init()` を呼びません）。

  ```cpp
  // include/service_client.h（抜粋）
  class ServiceClient {
   public:
      explicit ServiceClient(IService& service, int fallback = -1);
      int RunBasic(int x);
  
   private:
      IService& service_;
      int fallback_;
      bool initialized_;
  };
  ```

  ```cpp
  // src/service_client.cpp
  ServiceClient::ServiceClient(IService& service, int fallback)
      : service_(service), fallback_(fallback), initialized_(false) {}
  
  int ServiceClient::RunBasic(int x) {
      if (!initialized_) {
          service_.Init();
          initialized_ = true;
      }
      return service_.Compute(x);
  }
  ```

  > [!NOTE] プロダクションで実際に継承して使用する例
  >
  > ```cpp
  > class RealService : public IService {
  >  public:
  >     void Init() override { /* 初期化処理 */ }
  >     int Compute(int input) override { return input * 2; }
  > };
  > ```
  >
  > ```cpp
  > RealService service;
  > ServiceClient client(service);
  > int result = client.RunBasic(7);  // Init() のあと Compute(7) が呼ばれる
  > ```

- `ComputeWithOffset`: 引数で `IService` の参照を受け取り、`service.Compute(x)` の結果に `offset` を加算して返す自由関数です。

  ```cpp
  // src/service_client.cpp
  int ComputeWithOffset(IService& service, int x, int offset) {
      return service.Compute(x) + offset;
  }
  ```

##### 2. モックの作成

`ServiceClient` や `ComputeWithOffset` を単体テストするとき、先ほどの `RealService` のような実物（外部通信やハードウェア処理など）を動かさずにテストする必要があります。
そのために、`RealService` の代わりとなるモッククラス `MockService` を作成します。  
`RealService` と同じく `IService` を継承し、テスト中に呼び出される `Init()` と `Compute()` を `MOCK_METHOD` で定義します。

```cpp
// tests/mocks/mock_service.h
class MockService : public IService {
 public:
    MOCK_METHOD(void, Init, (), (override));
    MOCK_METHOD(int, Compute, (int input), (override));
};
```

##### 3. テストコード

プロダクションで渡していた `RealService` の代わりに `MockService` を渡し、期待通りにメソッドが呼ばれることと戻り値が正しいことを検証します。

- `ServiceClient::RunBasic()` のテスト: 2 回呼び出しても `Init()` が 1 回だけ呼ばれること（`.Times(1)`）、引数 `7` で `42`・引数 `8` で `48` が返ることを確認します。

  ```cpp
  // tests/test_seam_01_virtual_di.cpp
  TEST(Seam01VirtualDI, InitializesOnceAndComputesValues) {
      MockService mock_service;
      ServiceClient client(mock_service);

      EXPECT_CALL(mock_service, Init()).Times(1);
      EXPECT_CALL(mock_service, Compute(7)).WillOnce(Return(42));
      EXPECT_CALL(mock_service, Compute(8)).WillOnce(Return(48));

      EXPECT_EQ(client.RunBasic(7), 42);
      EXPECT_EQ(client.RunBasic(8), 48);
  }
  ```

  - ```cpp
    EXPECT_CALL(mock_service, Init()).Times(1);
    ```

    `mock_service.Init()` がちょうど 1 回だけ呼び出されることを期待値として設定します。

    このテストでは後続で `client.RunBasic()` を 2 回呼び出しますが、`Init()` が 0 回だったり 2 回呼ばれたりした場合はテスト失敗となります。

  - ```cpp
    EXPECT_CALL(mock_service, Compute(7)).WillOnce(Return(42));
    ```

    `mock_service.Compute()` が引数 `7` で 1 回だけ呼び出されることを期待値として設定し、そのときの戻り値を `42` と定義します（`.WillOnce(...)` を 1 つ指定しているため、暗黙的に `.Times(1)` として扱われます）。

    期待する値 `7` と異なる引数で呼ばれた場合や、呼び出されなかった場合もテスト失敗となります。次の行の `Compute(8)` も同様です。

  - ```cpp
    EXPECT_EQ(client.RunBasic(7), 42);
    EXPECT_EQ(client.RunBasic(8), 48);
    ```

    テスト対象を実際に実行し、`RunBasic()` が `Compute()` の戻り値（`42`・`48`）を返していることを検証します。  
    その後、`TEST` 関数を抜けて `mock_service` が破棄されるタイミングで、登録したすべての `EXPECT_CALL`（回数・引数）が満たされたかが自動で検証されます。

    > [!NOTE]
    > 複数の`EXPECT_CALL`の定義に順番は関係ありません。次のテストでも同じ結果になります。
    >
    > ```cpp
    > EXPECT_EQ(client.RunBasic(8), 48);
    > EXPECT_EQ(client.RunBasic(7), 42);
    > ```

- `ComputeWithOffset()` のテスト: 自由関数に `MockService` を直接渡し、`Compute(7)` が `42` を返したときに `+ 3` されて `45` になることを確認します。

  ```cpp
  // tests/test_seam_01_virtual_di.cpp
  TEST(Seam01VirtualDI, FreeFunctionAcceptsInterfaceByReference) {
      MockService mock_service;

      EXPECT_CALL(mock_service, Compute(7)).WillOnce(Return(42));

      EXPECT_EQ(ComputeWithOffset(mock_service, 7, 3), 45);
  }
  ```

> [!NOTE] なぜ手書きの偽クラス（C++）ではなく gmock を使うのか？
>
> 単純に固定値を返すだけであれば、`IService` を継承した偽クラスを普通に C++ で手書きしてもテストできます。しかし、テストが増えるにつれて手書きには次の負担が出てきます。
>
> - **呼び出し検証の実装コスト**: 「`Init()` がちょうど 1 回呼ばれたか」「`Compute()` に期待通りの引数が渡されたか」を検証するには、`call_count_` や `last_arg_` のような記録用メンバ変数をメソッドごとに自前で書く必要があります。
> - **ケースごとの挙動切り替え**: 「1 回目は失敗・2 回目は成功」「特定の引数だけ別値を返す」といった異常系・境界値テストが増えるたびに、偽クラスを量産するか、切り替え用フラグだらけの巨大なクラスになりがちです。
> - **失敗時の原因特定**: gmock は期待値と実際の呼び出し（引数・回数）の差分を自動で出力するため、テスト失敗時のデバッグが容易です。
>
> gmock を使えば、偽クラスの定義は `MOCK_METHOD` の 1 行だけで済み、戻り値や呼び出し検証を各テスト関数内に `EXPECT_CALL` で簡潔に書けます。

#### まとめ

- **使いどころ**: 新規に作成する C++ コードの基本形。
- **メリット**: テスト容易性が高い。ヘッダオンリーモックで完結するため Makefile の変更が不要。具象実装を `.cpp` に隠蔽できる。
- **トレードオフ**: 基底クラスが増える。`virtual` 呼び出しコストと vtable が発生する。
- **対応コード**: [service_interface.h](../include/service_interface.h), [service_client.h](../include/service_client.h), [mock_service.h](../tests/mocks/mock_service.h), [test_seam_01_virtual_di.cpp](../tests/test_seam_01_virtual_di.cpp)

---

### Seam-2: テンプレート ＋ DI

Seam-1 の `virtual` 呼び出しコストを避けたい場合のアプローチです。

#### 実装例

##### 1. プロダクションコード

ここでは、関数テンプレート `ExecuteFast` と、そこに渡して使う具象クラス `FastServiceImpl` の 2 つを扱います。Seam-1 のような抽象基底クラスは存在しません。

- `ExecuteFast`: 型パラメータ `ServiceT` の参照を受け取り、`service.Compute(x)` の結果を 2 倍にして返す関数テンプレートです。`ServiceT` には `Compute(int)` メソッドを持つ任意の型を指定できます。

  ```cpp
  // include/fast_client.h
  template <typename ServiceT>
  int ExecuteFast(ServiceT& service, int x) {
      return service.Compute(x) * 2;
  }
  ```

- `FastServiceImpl`: コンストラクタで `factor_` を受け取って保持するクラスです。`FastServiceImpl.Compute(int input)` は、受け取った `input` に `factor_` を加算して返します（`virtual` を使わない通常のメンバ関数として定義します）。

  ```cpp
  // include/fast_client.h
  class FastServiceImpl {
   public:
      explicit FastServiceImpl(int factor = 10) : factor_(factor) {}
      int Compute(int input) const { return input + factor_; }

   private:
      int factor_;
  };
  ```

  > [!NOTE] プロダクションで使用する例
  >
  > ```cpp
  > FastServiceImpl service(10);
  > int result = ExecuteFast(service, 5);  // (5 + 10) * 2 = 30
  > ```

##### 2. モックの作成

`ExecuteFast` を単体テストするとき、先ほどの `FastServiceImpl` の代わりとなるモッククラス `MockFastService` を作成します。

Seam-1 と異なり共通の基底クラスが存在しないため、`MockFastService` は**どのクラスも継承しません**。テンプレート引数 `ServiceT` は「同じシグネチャの `Compute(int)` を持っていること」だけをコンパイル時に要求するため、継承なしでそのまま差し替えられます。継承しないため、`MOCK_METHOD` の第 4 引数 `(override)` も不要です。

```cpp
// tests/test_seam_02_template_di.cpp
class MockFastService {
 public:
    MOCK_METHOD(int, Compute, (int input));
};
```

##### 3. テストコード

プロダクションで渡していた `FastServiceImpl` の代わりに `MockFastService` を渡します。`ExecuteFast(mock_service, 5)` と呼ぶだけでテンプレート型引数は自動的に `MockFastService` と推論されます（`ExecuteFast<MockFastService>(...)` と明示する必要はありません）。

```cpp
// tests/test_seam_02_template_di.cpp
TEST(Seam02TemplateDI, DoublesComputedValueWithoutVirtualOverhead) {
    MockFastService mock_service;

    EXPECT_CALL(mock_service, Compute(5)).WillOnce(Return(15));

    EXPECT_EQ(ExecuteFast(mock_service, 5), 30);
}
```

> [!NOTE] 参考: クラステンプレートに DI する場合
>
> 関数ではなくクラスへテンプレート DI する場合は、クラステンプレートの型引数で依存先を受け取ります。テスト時は `Client<MockFastService>` のように型引数を指定してインスタンス化します。
>
> ```cpp
> template <typename ServiceT>
> class FastClient {
>  public:
>     explicit FastClient(ServiceT& service) : service_(service) {}
>     int Execute(int x) { return service_.Compute(x) * 2; }
>  private:
>     ServiceT& service_;
> };
> ```
>
> ```cpp
> // テスト側
> MockFastService mock_service;
> FastClient<MockFastService> client(mock_service);
> ```

#### まとめ

- **使いどころ**: 割り込み近傍や高頻度ループなど、`virtual` 呼び出しのオーバーヘッドを避けたい箇所。
- **メリット**: 実行時コストゼロ（インライン展開可能）。基底クラスの継承が不要。Makefile の変更が不要。
- **トレードオフ**: 実装をヘッダに書く必要があり、コンパイル時間・コードサイズが増えやすい。テンプレート由来のコンパイルエラーが読みにくくなる。
- **対応コード**: [fast_client.h](../include/fast_client.h), [test_seam_02_template_di.cpp](../tests/test_seam_02_template_di.cpp)

---

### Seam-3: 薄いラッパークラス化

変更不可の既存 C グローバル関数（HAL や OS API など）を、Seam-1 と同じ仮想関数 ＋ DI の形へ持ち込むアプローチです。

#### 実装例

##### 1. プロダクションコード

ここでは、変更不可の既存 C 関数 `legacy_read_value`、それを包む `ILegacyApi`・`RealLegacyApi`、および利用側の `LegacyClient` の 4 つを扱います。

- `legacy_read_value`: 変更不可の既存 C グローバル関数です。

  ```cpp
  // include/legacy_c_api.h
  extern "C" int legacy_read_value(int channel);
  ```

- `ILegacyApi`: `ReadValue(int channel)` を純粋仮想関数として持つ基底クラスです。

  ```cpp
  // include/legacy_wrapper.h
  class ILegacyApi {
   public:
      virtual ~ILegacyApi() = default;
      virtual int ReadValue(int channel) = 0;
  };
  ```

- `RealLegacyApi`: `ILegacyApi` を継承し、`ReadValue()` の中で `legacy_read_value()` を 1 行呼び出すだけの薄いラッパーです。

  ```cpp
  // include/legacy_wrapper.h
  class RealLegacyApi : public ILegacyApi {
   public:
      int ReadValue(int channel) override { return legacy_read_value(channel); }
  };
  ```

- `LegacyClient`: コンストラクタで `ILegacyApi` の参照とスケール係数 `scale_` を受け取って保持します。`LegacyClient.GetScaledValue(int channel)` は、`api_.ReadValue(channel)` の結果に `scale_` を掛けて返します。

  ```cpp
  // include/legacy_wrapper.h（抜粋）
  class LegacyClient {
   public:
      LegacyClient(ILegacyApi& api, int scale);
      int GetScaledValue(int channel) const;

   private:
      ILegacyApi& api_;
      int scale_;
  };
  ```

  ```cpp
  // src/legacy_wrapper.cpp
  LegacyClient::LegacyClient(ILegacyApi& api, int scale) : api_(api), scale_(scale) {}

  int LegacyClient::GetScaledValue(int channel) const {
      return api_.ReadValue(channel) * scale_;
  }
  ```

  > [!NOTE] プロダクションで使用する例
  >
  > ```cpp
  > RealLegacyApi api;
  > LegacyClient client(api, 2);
  > int result = client.GetScaledValue(3);  // legacy_read_value(3) の結果を 2 倍して返す
  > ```

##### 2. モックの作成

`LegacyClient` を単体テストするとき、先ほどの `RealLegacyApi`（内部で実物の C 関数を呼ぶ）の代わりとなるモッククラス `MockLegacyApi` を作成します。  
`RealLegacyApi` と同じく `ILegacyApi` を継承し、`ReadValue()` を `MOCK_METHOD` で定義します（`RealLegacyApi` 自体は C 関数を 1 行呼ぶだけでロジックを持たないため、単体テスト対象外とします）。

```cpp
// tests/mocks/mock_legacy_api.h
class MockLegacyApi : public ILegacyApi {
 public:
    MOCK_METHOD(int, ReadValue, (int channel), (override));
};
```

##### 3. テストコード

プロダクションで渡していた `RealLegacyApi` の代わりに `MockLegacyApi` を `LegacyClient` へ渡します。`ReadValue(3)` が `50` を返すよう設定し、`GetScaledValue(3)` が `50 * 2 = 100` を返すことを検証します。

```cpp
// tests/test_seam_03_thin_wrapper.cpp
TEST(Seam03ThinWrapper, ScalesValueReturnedByWrappedCApi) {
    MockLegacyApi mock_api;
    LegacyClient client(mock_api, 2);

    EXPECT_CALL(mock_api, ReadValue(3)).WillOnce(Return(50));

    EXPECT_EQ(client.GetScaledValue(3), 100);
}
```

#### まとめ

- **使いどころ**: 既存 C グローバル関数（HAL、ドライバ API、OS システムコール等）を Seam-1 と同じ流儀でモック化したいとき。
- **メリット**: Makefile を触らず通常テストに統合できる。同一テストバイナリ内で本物の C 関数とモックを混在できる。
- **トレードオフ**: C 関数を 1 行呼ぶだけのラッパークラスが増える。呼び出し元のプロダクションコードを DI 構造へ変更する必要がある。
- **対応コード**: [legacy_c_api.h](../include/legacy_c_api.h), [legacy_wrapper.h](../include/legacy_wrapper.h), [mock_legacy_api.h](../tests/mocks/mock_legacy_api.h), [test_seam_03_thin_wrapper.cpp](../tests/test_seam_03_thin_wrapper.cpp)

---

### Seam-4: リンク時すり替え（Link Seam）

プロダクションコードに一切手を加えず、リンクするオブジェクトファイル（`.o`）を差し替えることで依存先を切り替えるアプローチです。

#### 実装例

##### 1. プロダクションコード

ここでは、既存の C 関数 `legacy_read_value` と、それを直接呼び出す `ReadLegacyWithOffset` の 2 つを扱います。Seam-3 のようなラッパーや DI はありません。

- `legacy_read_value`: プロダクション側の既存 C グローバル関数の実装です。

  ```cpp
  // src/legacy_c_api.cpp
  extern "C" int legacy_read_value(int channel) {
      return channel * 100;
  }
  ```

- `ReadLegacyWithOffset`: `legacy_read_value(channel)` を直接呼び出し、その結果に `offset` を加算して返す関数です。

  ```cpp
  // src/legacy_direct_user.cpp
  int ReadLegacyWithOffset(int channel, int offset) {
      return legacy_read_value(channel) + offset;
  }
  ```

##### 2. 偽 C 関数とモックの作成

`ReadLegacyWithOffset` を単体テストするとき、内部で直接呼び出している本物の `legacy_read_value`（`src/legacy_c_api.o`）を動かさずにテストするため、リンク時に差し込む偽 C 関数とモックを用意します。以下の 3 つの要素で構成します。

- `FakeLegacyCApiMock`（モッククラス）: C 関数 `legacy_read_value()` の呼び出しを gmock で制御・検証するためのモッククラスです。

  ```cpp
  // tests/link_seam/fake_legacy_c_api.h（抜粋）
  namespace poc {
  namespace link_seam {

  class FakeLegacyCApiMock {
   public:
      MOCK_METHOD(int, legacy_read_value, (int channel));
  };

  }  // namespace link_seam
  }  // namespace poc
  ```

- `g_active_mock`（橋渡し用のグローバルポインタ）: C 関数には引数でモックを渡せないため、テスト中のモックを共有するグローバルポインタを用意します。ヘッダで `extern` 宣言し、`.cpp` で実体を `nullptr` として定義します。

  ```cpp
  // tests/link_seam/fake_legacy_c_api.h（抜粋）
  namespace poc {
  namespace link_seam {
  extern FakeLegacyCApiMock* g_active_mock;
  }  // namespace link_seam
  }  // namespace poc
  ```

  ```cpp
  // tests/link_seam/fake_legacy_c_api.cpp（抜粋）
  namespace poc {
  namespace link_seam {
  FakeLegacyCApiMock* g_active_mock = nullptr;
  }  // namespace link_seam
  }  // namespace poc
  ```

- 偽の `legacy_read_value`（呼び出しを転送する C 関数）: 本物の `src/legacy_c_api.cpp` と同じ `extern "C"` シンボル名で定義し、呼ばれたら `g_active_mock` へ処理を転送します。

  ```cpp
  // tests/link_seam/fake_legacy_c_api.cpp（抜粋）
  extern "C" int legacy_read_value(int channel) {
      if (poc::link_seam::g_active_mock != nullptr) {
          return poc::link_seam::g_active_mock->legacy_read_value(channel);
      }
      return -1;
  }
  ```

##### 3. Makefile でのリンク差し替え

テストバイナリのリンク時に、本物の `legacy_c_api.o` を除外して `fake_legacy_c_api.o` を代わりにリンクします（詳細は [Makefile](../Makefile) を参照）。

```makefile
LINK_SEAM_LIB_OBJS := $(filter-out $(OBJ_DIR)/legacy_c_api.o, $(LIB_OBJS))
LINK_SEAM_SRCS     := tests/link_seam/test_seam_04_link_seam.cpp tests/link_seam/fake_legacy_c_api.cpp
```

##### 4. テストコード

テストの前後処理を共通化できる `TEST_F`（テストフィクスチャ）を使い、各テストの開始時（`SetUp()`）に `g_active_mock` へモックを登録し、終了時（`TearDown()`）に必ず `nullptr` へ戻します。

`ReadLegacyWithOffset(2, 3)` を呼ぶと、リンク時にすり替えられた偽 `legacy_read_value(2)` が `mock_` を経由して `77` を返し、結果として `77 + 3 = 80` になることを検証します。

```cpp
// tests/link_seam/test_seam_04_link_seam.cpp
class Seam04LinkSeamTest : public ::testing::Test {
 protected:
    void SetUp() override { g_active_mock = &mock_; }
    void TearDown() override { g_active_mock = nullptr; }  // 次テストへのリーク防止

    FakeLegacyCApiMock mock_;
};

TEST_F(Seam04LinkSeamTest, ReplacesLegacyCFunctionAtLinkTime) {
    EXPECT_CALL(mock_, legacy_read_value(2)).WillOnce(Return(77));

    EXPECT_EQ(ReadLegacyWithOffset(2, 3), 80);
}
```

#### まとめ

- **使いどころ**:
  - HAL・ドライバ・外部 SDK などの下位 C レイヤーを、テスト環境全体で一律に偽物へ差し替えたいとき
  - レガシーコードに 1 行も手を加えず、リファクタリング前の安全網（特性テスト）を先に張りたいとき
  - プロダクションバイナリに `virtual` や DI 用のポインタを一切残したくないとき
- **メリット**: プロダクションコード変更ゼロ。実行時コストゼロ。下位レイヤーをプロジェクト一律で 1 箇所だけ差し替える構成なら Makefile の変更も最小限で済む。
- **トレードオフ**:
  - **テスト単位で個別の `.o` を差し替え始めると Makefile が破綻する**（組み合わせごとに別バイナリが必要になるため、使う場合はレイヤー単位の一律差し替えに限定する）。
  - C 関数からモックへ橋渡しするグローバルポインタ（`g_active_mock`）が必要になり、`TearDown()` でのリセット漏れや並列テストで壊れやすい。
  - 同一テストバイナリ内で本物の C 関数と偽物を混在できない。
- **対応コード**: [legacy_direct_user.h](../include/legacy_direct_user.h), [fake_legacy_c_api.h](../tests/link_seam/fake_legacy_c_api.h), [fake_legacy_c_api.cpp](../tests/link_seam/fake_legacy_c_api.cpp), [test_seam_04_link_seam.cpp](../tests/link_seam/test_seam_04_link_seam.cpp), [Makefile](../Makefile)

---

## Behavior: モックの振る舞い定義（gmock の機能）

Seam で差し替えたモックに対し、テストケースに応じて **「どう振る舞わせるか（戻り値・引数書き換え等）」** と **「どう検証するか（警告制御・呼び出し回数の遷移等）」** を定義する代表的な 3 パターンを解説します。  
いずれの例も `Seam-1` で定義した `IService`・`ServiceClient`・`MockService` を前提とします。

### Behavior-1: Out 引数（ポインタ / 参照）

ポインタや参照の引数経由で結果値を書き戻し、戻り値で成否を返す関数をモック化するパターンです。

#### 実装例

##### 1. プロダクションコード

ここでは、テスト対象として `IService::ReadPtr()` に依存する `ServiceClient::FetchWithPtr()` と、`IService::ReadRef()` に依存する `ServiceClient::FetchWithRef()` の 2 つを扱います。

- `IService::ReadPtr` / `ReadRef`: 読み取りに成功したら引数（ポインタまたは参照）に値を書き込んで `true` を返し、失敗したら `false` を返す純粋仮想関数です。

  ```cpp
  // include/service_interface.h（抜粋）
  class IService {
   public:
      virtual bool ReadPtr(int* out_value) = 0;
      virtual bool ReadRef(int& out_value) = 0;
  };
  ```

- `ServiceClient::ServiceClient`（コンストラクタ）: 依存先の `IService&` と、読み取り失敗時に返す `fallback_` を受け取って保持します。

  ```cpp
  // src/service_client.cpp
  ServiceClient::ServiceClient(IService& service, int fallback)
      : service_(service), fallback_(fallback), initialized_(false) {}
  ```

- `ServiceClient::FetchWithPtr`: ローカル変数 `value` のポインタを `ReadPtr()` に渡します。成功（`true`）なら書き込まれた `value` を返し、失敗（`false`）ならコンストラクタで渡された `fallback_` を返します。

  ```cpp
  // src/service_client.cpp
  int ServiceClient::FetchWithPtr() {
      int value = 0;
      if (!service_.ReadPtr(&value)) {
          return fallback_;
      }
      return value;
  }
  ```

- `ServiceClient::FetchWithRef`: 参照版の `ReadRef()` を呼び出し、同様に成功時は `value`、失敗時は `fallback_` を返します。

  ```cpp
  // src/service_client.cpp
  int ServiceClient::FetchWithRef() {
      int value = 0;
      if (!service_.ReadRef(value)) {
          return fallback_;
      }
      return value;
  }
  ```

##### 2. モック定義（抜粋）

`MockService` に `ReadPtr` と `ReadRef` の `MOCK_METHOD` を定義します。

```cpp
// tests/mocks/mock_service.h（抜粋）
class MockService : public IService {
 public:
    MOCK_METHOD(bool, ReadPtr, (int* out_value), (override));
    MOCK_METHOD(bool, ReadRef, (int& out_value), (override));
};
```

##### 3. テストコード

ポインタ版・参照版の成功ケースと、失敗時に `fallback_` が返るケースを検証します。

- 成功ケース（ポインタ Out 引数）

  `ReadPtr()` が成功したときに`FetchWithPtr()` が書き込まれた値 (`123`) を返すことを検証します。
  
  `MockService::ReadPtr()`に設定する期待値と振る舞いの内容は、「任意の引数で 1 回呼ばれること」と「ポインタ参照先へ `123` を書き込んで `true` を返すこと」です。

  ```cpp
  // tests/test_behavior_01_out_args.cpp
  TEST(Behavior01OutArgs, SetsPointerOutArgument) {
      MockService mock_service;
      ServiceClient client(mock_service, -1);  // fallback_ = -1

      EXPECT_CALL(mock_service, ReadPtr(_))
          .WillOnce(DoAll(SetArgPointee<0>(123), Return(true)));

      EXPECT_EQ(client.FetchWithPtr(), 123);
  }
  ```

  - `ReadPtr(_)`: `_` は任意の引数にマッチするマッチャです。渡されるローカル変数のアドレス自体は問わないため `_` を使います。
  - `SetArgPointee<0>(123)`: 第 0 引数（0 始まり）のポインタ参照先に `123` を書き込みます。
  - `DoAll(..., Return(true))`: 複数のアクションを順番に実行し、最後のアクション（`Return(true)`）をメソッドの戻り値として返します。

- 失敗ケース（ポインタ Out 引数）

  `ReadPtr()` が失敗したときに `FetchWithPtr()` が `fallback_`（`-1`）を返すことを検証します。
  
  失敗時は引数へ値を書き込まないため、`SetArgPointee` や `DoAll` は不要で `Return(false)` のみを指定します。

  ```cpp
  // tests/test_behavior_01_out_args.cpp
  TEST(Behavior01OutArgs, ReturnsFallbackWhenPointerReadFails) {
      MockService mock_service;
      ServiceClient client(mock_service, -1);

      EXPECT_CALL(mock_service, ReadPtr(_)).WillOnce(Return(false));

      EXPECT_EQ(client.FetchWithPtr(), -1);
  }
  ```

- 成功ケース（参照 Out 引数）

  `ReadRef()` が成功したときに`FetchWithRef()` が書き込まれた値（`456`）を返すことを検証します。
  
  ポインタではなく参照引数へ書き込むため、`SetArgPointee` の代わりに `SetArgReferee<0>(456)` を使います。

  ```cpp
  // tests/test_behavior_01_out_args.cpp
  TEST(Behavior01OutArgs, SetsReferenceOutArgument) {
      MockService mock_service;
      ServiceClient client(mock_service, -1);

      EXPECT_CALL(mock_service, ReadRef(_))
          .WillOnce(DoAll(SetArgReferee<0>(456), Return(true)));

      EXPECT_EQ(client.FetchWithRef(), 456);
  }
  ```

#### まとめ

- **使いどころ**: ポインタや参照の引数経由で結果値を書き戻し、戻り値で成否（`bool` やエラーコード）を返す関数。
- **メリット**: C スタイルの Out 引数 API をそのままテストできる。
- **トレードオフ**: 引数インデックス `<N>` の指定がシグネチャ変更に弱い。
- **対応コード**: [service_interface.h](../include/service_interface.h), [service_client.cpp](../src/service_client.cpp), [mock_service.h](../tests/mocks/mock_service.h), [test_behavior_01_out_args.cpp](../tests/test_behavior_01_out_args.cpp)

---

### Behavior-2: `NiceMock` / `StrictMock`

`EXPECT_CALL` を設定していないモックメソッドが呼ばれたときの挙動（警告の抑制・テスト失敗扱い）を制御するパターンです。

#### 実装例

##### 1. プロダクションコード

ここでは `Seam-1` と同じ `ServiceClient::RunBasic(int x)` をテスト対象とします。初回呼び出し時は内部で `Init()` と `Compute(x)` の 2 つが呼ばれます。

```cpp
// src/service_client.cpp（Seam-1 より再掲）
int ServiceClient::RunBasic(int x) {
    if (!initialized_) {
        service_.Init();
        initialized_ = true;
    }
    return service_.Compute(x);
}
```

##### 2. テストコード

素の `MockService`（デフォルトの NaggyMock）で `Init()` の `EXPECT_CALL` を省くと、テスト自体は通るものの標準出力に `Uninteresting mock function call` 警告が出力されます。`NiceMock` / `StrictMock` でラップすると、この挙動を切り替えられます。

- `NiceMock<MockService>` を使う場合:

  テストの関心事である `Compute(10)` だけを検証したいケースです。`NiceMock` でラップすることで、`Init()` の `EXPECT_CALL` を書かなくても警告が出ずに無視されます（戻り値があるメソッドが無視された場合は、型のデフォルト値 — `int` なら `0`、`bool` なら `false`、ポインタなら `nullptr` 等 — が返ります）。

  ```cpp
  // tests/test_behavior_02_nice_strict_mock.cpp
  TEST(Behavior02NiceStrictMock, NiceMockIgnoresUninterestingCalls) {
      NiceMock<MockService> mock_service;
      ServiceClient client(mock_service);

      // EXPECT_CALL(mock_service, Init()).Times(1);  // これを書かなくても警告が出ずに無視される。
      EXPECT_CALL(mock_service, Compute(10)).WillOnce(Return(99));

      EXPECT_EQ(client.RunBasic(10), 99);
  }
  ```

- `StrictMock<MockService>` を使う場合:

  期待した以外のメソッド呼び出しを一切許さないケースです。`StrictMock` では `EXPECT_CALL` のない呼び出しが発生した時点で即座にテスト失敗となるため、内部で呼ばれる `Init()` も明示的に記述する必要があります。

  ```cpp
  // tests/test_behavior_02_nice_strict_mock.cpp
  TEST(Behavior02NiceStrictMock, StrictMockRequiresAllCallsToBeExpected) {
      StrictMock<MockService> mock_service;
      ServiceClient client(mock_service);

      EXPECT_CALL(mock_service, Init()).Times(1);  // これを書かないとテスト失敗になる
      EXPECT_CALL(mock_service, Compute(10)).WillOnce(Return(99));

      EXPECT_EQ(client.RunBasic(10), 99);
  }
  ```

#### まとめ

| ラッパー | `EXPECT_CALL` のない呼び出しへの挙動 | 使いどころ |
| :--- | :--- | :--- |
| `NiceMock<T>` | 警告を出さず無視（型のデフォルト値を返す） | 通常の単体テスト（関心事だけに `EXPECT_CALL` を書きたい場合） |
| 素の `T` (NaggyMock) | 標準出力に `Uninteresting mock function call` 警告を出す | デフォルト |
| `StrictMock<T>` | 即座にテスト失敗とする | 意図しない副作用（ハードウェア制御コマンド送信など）を絶対に許さない箇所 |

- **使いどころ**: テストの関心外である初期化関数やログ出力などの呼び出し警告を制御したいとき、または予期しない呼び出しを厳格に検出したいとき。
- **トレードオフ**: `NiceMock` はノイズが減る代わりに想定外の呼び出しを見逃しやすい。`StrictMock` は意図しない副作用を確実に検知できる代わりに、内部手順のわずかな変更でテストが壊れやすい。
- **対応コード**: [service_client.cpp](../src/service_client.cpp), [test_behavior_02_nice_strict_mock.cpp](../tests/test_behavior_02_nice_strict_mock.cpp)

---

### Behavior-3: 連続呼び出し・状態遷移

リトライ処理やポーリングなど、同じメソッドが複数回呼ばれたときに呼び出し回数ごとの戻り値や振る舞いを切り替えるパターンです。

#### 実装例

##### 1. プロダクションコード

ここでは、テスト対象として `IService::Send()` に依存する `ServiceClient::SendWithRetry()` と、その引数型 `Request` を扱います。

- `Request` と `IService::Send`: 送信データを表す構造体と、送信成否を `bool` で返す純粋仮想関数です。

  ```cpp
  // include/service_interface.h（抜粋）
  struct Request {
      int id;
      int value;
  };

  class IService {
   public:
      virtual bool Send(const Request& req) = 0;
  };
  ```

- `ServiceClient::SendWithRetry`: `service_.Send(req)` を最大 `max_attempts` 回まで繰り返し呼び出します。途中で `true` が返ったらその時点でリトライを打ち切って `true` を返し、すべて失敗したら `false` を返します。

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

##### 2. モック定義（抜粋）

`MockService` に `Send` の `MOCK_METHOD` を定義します。

```cpp
// tests/mocks/mock_service.h（抜粋）
class MockService : public IService {
 public:
    MOCK_METHOD(bool, Send, (const Request& req), (override));
};
```

##### 3. テストコード

2 回目のリトライで成功するケースと、最大回数すべて失敗するケースを検証します。

- 2 回目で成功するケース:

  1 回目が失敗し 2 回目で成功したときに、`SendWithRetry()` が `true` を返してループを抜けることを検証します。`MockService::Send()` には「1 回目は `false`、2 回目は `true` を返す」という連続した振る舞いを設定します。

  ```cpp
  // tests/test_behavior_03_state_transition.cpp
  TEST(Behavior03StateTransition, SucceedsOnSecondAttemptAfterInitialFailure) {
      MockService mock_service;
      ServiceClient client(mock_service);

      EXPECT_CALL(mock_service, Send(_))
          .WillOnce(Return(false))  // 1 回目
          .WillOnce(Return(true));  // 2 回目

      const Request req{1, 100};
      EXPECT_TRUE(client.SendWithRetry(req, 3));
  }
  ```

  - `.WillOnce(...)` を繋げた順に 1 回目・2 回目の戻り値が消費されます。
  - `.WillOnce(...)` を 2 つ繋げると暗黙に「ちょうど 2 回呼ばれること（`.Times(2)`）」も検証されるため、最大 3 回のうち 2 回目でループを抜けていることも同時に保証されます（3 回目が呼ばれたらテスト失敗になります）。

- すべて失敗するケース:

  最大回数（3 回）すべて失敗したときに、`SendWithRetry()` が `false` を返すことを検証します。`Return(false)` を 3 回繋げて指定します。

  ```cpp
  // tests/test_behavior_03_state_transition.cpp
  TEST(Behavior03StateTransition, FailsWhenAllAttemptsFail) {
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

  > [!NOTE] 最後の状態以降ずっと同じ値を返したい場合
  >
  > 呼び出し回数の上限を縛らず「2 回目以降は何度呼ばれても `true` を返す」ようにしたい場合は、末尾に `.WillRepeatedly(...)` を付けます。
  >
  > ```cpp
  > EXPECT_CALL(mock_service, Send(_))
  >     .WillOnce(Return(false))
  >     .WillRepeatedly(Return(true));
  > ```

#### まとめ

- **使いどころ**: リトライ処理やポーリングなど、「1 回目は失敗、2 回目は成功」といった呼び出し回数ごとの挙動変化を検証したいとき。
- **メリット**: `.WillOnce(...)` をチェーンするだけで状態遷移を直感的に書ける。
- **トレードオフ**: 呼び出し回数に強く依存するため、リトライ回数やポーリング回数の仕様変更でテスト修正が必要になる。
- **対応コード**: [service_interface.h](../include/service_interface.h), [service_client.cpp](../src/service_client.cpp), [mock_service.h](../tests/mocks/mock_service.h), [test_behavior_03_state_transition.cpp](../tests/test_behavior_03_state_transition.cpp)
