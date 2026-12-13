# gmock-poc (Makefile + C++14 / Rocky Linux 8)

Makefile を使用する Linux サーバー組み込み C++ プロジェクト向けの GoogleMock (gmock) 実装パターン集および動作確認用 PoC リポジトリ。

## パターンの分類

このリポジトリでは、gmock を使う際のパターンを「Seam（依存の差し替え方式）」と「Behavior（モックの振る舞い定義）」の 2 つに分けて整理している。いずれもメリットとトレードオフがあるため、要件（性能制約・変更範囲・Makefile の保守性）に応じて使い分ける。

- **Seam（依存の差し替え方式）**: プロダクションコードとテストの境界（Seam）をどう作るか
- **Behavior（モックの振る舞い定義）**: 差し替えたモックの挙動と検証をどう書くか

## Seam: 依存の差し替え方式（Seam-1〜Seam-4）

| ID | 方式 | メリット | トレードオフ（コスト・制約） | サンプル |
| :-: | :--- | :--- | :--- | :--- |
| Seam-1 | 仮想関数 ＋ DI | テストが書きやすい。Makefile 変更不要。実装を `.cpp` に隠蔽できる | インターフェースクラスが増える。`virtual` 呼び出しコスト・vtable が発生する | [test_seam_01_virtual_di.cpp](tests/test_seam_01_virtual_di.cpp) |
| Seam-2 | テンプレート ＋ DI | `virtual` コストゼロ（インライン展開可）。継承不要 | 実装をヘッダに書く必要があり、コンパイル時間・コードサイズが増えやすい | [test_seam_02_template_di.cpp](tests/test_seam_02_template_di.cpp) |
| Seam-3 | 薄いラッパークラス化 | 既存 C API を Seam-1 と同じ流儀で扱える。同一バイナリ内で本物・偽物を混在可能 | ラッパーのボイラープレートが増える。呼び出し元のプロダクションコードに DI の手を入れる必要がある | [test_seam_03_thin_wrapper.cpp](tests/test_seam_03_thin_wrapper.cpp) |
| Seam-4 | リンク時すり替え | プロダクションコード変更ゼロ。実行時コストゼロ。下位層一律差し替えなら Makefile 変更も 1 箇所 | テスト単位で個別差し替えすると Makefile が破綻。グローバル状態管理が必要。本物・偽物の混在不可 | [test_seam_04_link_seam.cpp](tests/link_seam/test_seam_04_link_seam.cpp) |

## Behavior: モックの振る舞い定義（Behavior-1〜Behavior-3）

| ID | テクニック | メリット | トレードオフ（コスト・制約） | サンプル |
| :-: | :--- | :--- | :--- | :--- |
| Behavior-1 | Out 引数 (`SetArgPointee` / `Referee`) | C スタイルのポインタ/参照引数 API をそのままテストできる | 引数インデックス `<N>` 指定がシグネチャ変更に弱い | [test_behavior_01_out_args.cpp](tests/test_behavior_01_out_args.cpp) |
| Behavior-2 | `NiceMock` / `StrictMock` | 関心外の警告を消せる（`Nice`）／予期しない呼び出しを確実に検知できる（`Strict`） | `Nice` は想定外の呼び出しを見逃しやすい／`Strict` は内部変更でテストが壊れやすい | [test_behavior_02_nice_strict_mock.cpp](tests/test_behavior_02_nice_strict_mock.cpp) |
| Behavior-3 | 連続呼び出し (`.WillOnce` チェーン) | リトライや状態遷移を直感的に書ける | 呼び出し回数に強く依存するため、リトライ回数等の変更でテスト修正が必要 | [test_behavior_03_state_transition.cpp](tests/test_behavior_03_state_transition.cpp) |

## 前提環境

- OS: Rocky Linux 8 (RHEL 8 互換)
- コンパイラ: 標準 GCC 8 (`-std=c++14`)
- ビルドシステム: GNU Make (`Makefile`)
- テストフレームワーク: GoogleTest / GoogleMock `v1.14.0`（C++14 対応の最終安定版、コンテナ内 `/usr/local` にインストール済み）

## ドキュメント

基本と応用を分離している。まず基本編で Seam / Behavior の各パターンのトレードオフを把握し、必要に応じて応用編を参照する。

- **基本編**: [docs/01_basics.md](docs/01_basics.md) — Seam-1〜4（依存の差し替え方式）と Behavior-1〜3（モックの振る舞い定義）の解説
- **応用編**: [docs/02_advanced.md](docs/02_advanced.md) — `ON_CALL` / `Matcher` / `InSequence` / `Invoke`、アンチパターン集、GCC 8 / C++14 / ASan 運用 Tips

## クイックスタート

### 方法 A: VS Code Dev Containers で開く

1. このリポジトリを VS Code で開き、`Reopen in Container` を実行する（`.devcontainer/devcontainer.json` を使用）。
2. コンテナ内のターミナルで以下を実行する。

```bash
make all        # プロダクションバイナリ build/app をビルド
make test       # 全テスト (Seam-1〜4, Behavior-1〜3, 応用編) をビルド＆実行
make test-asan  # AddressSanitizer + UBSan 有効で全テストを実行
```

### 方法 B: Docker CLI / Podman CLI から直接実行する

```bash
docker build -t gmock-poc-rocky8 -f .devcontainer/Dockerfile .devcontainer
docker run --rm -v "$(pwd):/workspace" gmock-poc-rocky8 make test
docker run --rm -v "$(pwd):/workspace" gmock-poc-rocky8 make test-asan
```

## ディレクトリ構成

```text
.
├── .devcontainer/          # Rocky Linux 8 + GCC 8 + GoogleTest v1.14.0 コンテナ設定
├── Makefile                # Seam-1〜3 / Behavior-1〜3 は自動検出、Seam-4 のみリンク差し替えルールを定義
├── docs/
│   ├── 01_basics.md        # 基本編 (Seam-1〜4, Behavior-1〜3)
│   └── 02_advanced.md      # 応用編 (Matcher, InSequence, Invoke, アンチパターン, 運用Tips)
├── include/                # プロダクションヘッダ
├── src/                    # プロダクションソース
└── tests/
    ├── mocks/              # ヘッダオンリーモック (Makefile 変更不要)
    ├── test_seam_01_*.cpp 〜 test_seam_03_*.cpp
    ├── test_behavior_01_*.cpp 〜 test_behavior_03_*.cpp
    ├── test_advanced.cpp   # 応用編の動作確認テスト
    └── link_seam/          # Seam-4 専用ディレクトリ（偽 .cpp + テスト）
```
