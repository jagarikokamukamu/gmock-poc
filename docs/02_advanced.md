# 応用編: 実務テクニック・アンチパターン・運用 Tips

基本編（Seam-1〜4, Behavior-1〜3）を押さえた上で、テストの保守性を高めるための応用機能と、Rocky Linux 8 / GCC 8 / C++14 環境での運用上の注意点をまとめる。

このドキュメントのコード例は [tests/test_advanced.cpp](../tests/test_advanced.cpp) で実際にビルド・実行できる。

---

## 1. `ON_CALL` と `EXPECT_CALL` の使い分け

テストが脆くなる主因の一つは、すべてのモック呼び出しに `EXPECT_CALL` を書いてしまうことにある。役割を明確に分ける。

| 構文          | 役割                                               | 呼ばれなかったとき |
| :------------ | :------------------------------------------------- | :----------------- |
| `ON_CALL`     | モックの**デフォルト動作（スタブ）**を定義する     | 失敗にならない     |
| `EXPECT_CALL` | テスト対象の**契約・呼び出し回数や引数**を検証する | 失敗になる         |

### 推奨パターン: フィクスチャの `SetUp()` に `NiceMock` + `ON_CALL`

共通の正常系デフォルト動作を `SetUp()` に `ON_CALL` で書いておき、各 `TEST_F` では「そのテストケース固有の条件・検証」だけを書く。

```cpp
class AdvancedServiceTest : public ::testing::Test {
 protected:
    void SetUp() override {
        ON_CALL(mock_service_, Compute(_)).WillByDefault(Return(10));
        ON_CALL(mock_service_, Send(_)).WillByDefault(Return(true));
    }

    NiceMock<MockService> mock_service_;
};
```

---

## 2. `Matcher` の基本

引数の一致条件を柔軟に表現できる。よく使うものだけ覚えれば十分。

| Matcher                 | 用途                                             | 例                                                               |
| :---------------------- | :----------------------------------------------- | :--------------------------------------------------------------- |
| `_`                     | 任意の値にマッチ                                 | `Compute(_)`                                                     |
| `Ge(v)`, `Lt(v)` 等     | 大小比較                                         | `Compute(Ge(0))`                                                 |
| `StrEq("...")`          | `const char*` の文字列比較（ポインタ比較を防ぐ） | `Log(StrEq("done"))`                                             |
| `Field(&T::m, matcher)` | 構造体の特定メンバを検証                         | `Field(&Request::id, 7)`                                         |
| `AllOf(m1, m2)`         | 複数条件の AND                                   | `AllOf(Field(&Request::id, 7), Field(&Request::value, Ge(100)))` |

---

## 3. 呼び出し順序の検証 (`InSequence`)

通常、`EXPECT_CALL` の順序は問われない。初期化→処理→終了通知のように**順序自体が仕様**である場合のみ、スコープ内に `InSequence` を宣言する。

```cpp
{
    InSequence seq;
    EXPECT_CALL(mock_service_, Init());
    EXPECT_CALL(mock_service_, Compute(3)).WillOnce(Return(30));
    EXPECT_CALL(mock_service_, Log(StrEq("done")));
}
```

- 順序が仕様でない箇所に `InSequence` を使うと、リファクタリングのたびにテストが壊れるため乱用しない。

---

## 4. コールバック・カスタム動作 (`Invoke`)

組み込みアクション（`Return`, `SetArgPointee`）だけでは表現できない振る舞いは `Invoke` にラムダを渡して記述する。

### コールバックの実行

```cpp
EXPECT_CALL(mock_service_, ProcessAsync(4, _))
    .WillOnce(Invoke([](int input, std::function<void(int)> cb) {
        cb(input * 10);
    }));
```

> [!NOTE] 多数回の呼び出しで異なる値を返す
>
> 10 回・100 回のように `.WillOnce(...)` を並べにくいケースでは、配列やカウンタをラムダでキャプチャして `.WillRepeatedly(Invoke(...))` で返す。センサーログ等の大規模データを CSV / JSON から使う場合も、`Invoke` 内でファイル I/O を行わず、テスト冒頭（または `SetUp()`）でメモリ上へ事前読み込みしておく。
>
> ```cpp
> // 1. 事前読み込み（ファイル I/O はここで完結させる）
> const std::vector<int> values = LoadValuesFromCsv("tests/testdata/sensor_log.csv");
> ASSERT_FALSE(values.empty());
> 
> // 2. Invoke 内はメモリ上の配列から返すだけ
> size_t idx = 0;
> EXPECT_CALL(mock_service, Compute(_))
>     .Times(values.size())
>     .WillRepeatedly(Invoke([&values, &idx](int) {
>         return values[idx++];
>     }));
> ```

---

## 5. アンチパターン集

### モックの過剰使用（値オブジェクトまでモック化）

データ構造や純粋な計算ロジック（I/O や外部状態を持たないクラス）はモック化せず、本物をそのままテストに使う。モック対象は**境界（ハードウェア、OS API、ネットワーク、時刻、ファイル I/O、他モジュールとのインターフェース）**に絞る。

### 実装詳細への密結合

「内部でヘルパー関数 A を 1 回呼び、次に B を 2 回呼ぶ」といった内部手順をすべて `EXPECT_CALL` で縛ると、仕様が変わっていないリファクタリングでテストが壊れる。基本は「入力に対する戻り値・状態変化・外部境界への呼び出し」を検証する。

### インターフェースの仮想デストラクタ忘れ

`IService` に `virtual ~IService() = default;` が無いと、基底クラスポインタ経由での破棄が未定義動作になるうえ、GCC の `-Wall` でも警告（`-Wnon-virtual-dtor` 等）の原因になる。

### `private` メンバ関数を直接モック・テストしようとする

`private` 関数をモック化したくなった場合、設計上「別クラスに切り出すべき責務が混在している」サインであることが多い。無理に `FRIEND_TEST` や `protected` 化を増やす前に、責務を分離して DI できないか検討する。

### Seam-4（リンク時すり替え）のテスト単位での個別乱用と `--wrap` について

Seam-4 は HAL 等の下位レイヤーをプロジェクト一律で差し替える用途では有効だが、テストファイルごとに別々の `.o` を差し替え始めると専用バイナリと Makefile ルールが増殖して破綻する。派生手法として GNU ld の `-Wl,--wrap=func` もあるが、リンクオプションが肥大化し C++ のマングル名やインライン展開とも相性が悪いため、こちらも一律差し替えできる下位 C API に限定する。

---

## 6. Rocky Linux 8 / GCC 8 / C++14 運用 Tips

### GoogleTest は `v1.14.0` に固定する

GoogleTest `v1.15.0` 以降は C++17 が必須となる。Rocky Linux 8 の標準 GCC 8 + `-std=c++14` 環境では、C++14 対応の最終安定版である **`v1.14.0`** を使用する（[Dockerfile](../.devcontainer/Dockerfile) 参照）。

### 旧マクロ `MOCK_METHODn` ではなく `MOCK_METHOD` を使う

GoogleTest `v1.10` 以降で導入された統一マクロ `MOCK_METHOD(戻り値, 関数名, (引数...), (修飾子...))` を使用する。引数の個数を数える必要がなく、`const` や `override` も明示しやすい。

### `-Wall -Wextra -Wpedantic` 下での警告対策

- テスト側のモック定義で `override` を必ず付ける（基底クラスのシグネチャ変更時にコンパイルエラーで検知できる）。
- `Makefile` の `TEST_CXXFLAGS` で `/usr/local/include` を読み込む際、GoogleTest 側のヘッダ警告を避けたい場合は `-isystem /usr/local/include` に切り替える。

### AddressSanitizer / UndefinedBehaviorSanitizer の活用

Rocky Linux 8 で `-fsanitize=address,undefined` を使うには、`gcc-c++` に加えて **`libasan` と `libubsan` パッケージのインストールが必要**。このリポジトリのコンテナには導入済みで、以下でメモリ破壊・リーク・未定義動作を検出できる。

```bash
make test-asan
```
