# CLAUDE.md — Katachi for Windows (WinUI 3 / C++/WinRT)

## 0. 結論

**Windows App SDK の `Windows.Graphics.Imaging` だけで画像フォーマット変換を行う、外部画像ライブラリ非依存の WinUI 3 デスクトップアプリを作る。**

変換ロジックは XAML に一切依存しない静的ライブラリ `Katachi.Core` に隔離し、TDD の対象はそこだけとする。`Katachi.App`(WinUI 3)は Core を呼ぶだけの薄い層に保つ。

---

## 1. 前提

- 開発者は単独。AI 協働前提(Claude Code が実装 → Codex がレビュー → 修正指示に反映)。
- 本リポジトリは既存 Katachi(Qt6/C++20, GPLv3)の **再実装** であり、**移植ではない**。
  - **重要**: Qt 版のソースコードを 1 行でも複製・翻案した時点で本プロジェクトは GPLv3 の派生物になる。MIT を維持する意図があるため、Qt 版からは **仕様・UI の考え方のみ** を参照し、コードは参照しない・写さない。
  - この判断に迷うコードを書きそうになったら、実装せずに質問すること。
- 対象 OS: Windows 11 22H2 以降を主対象、Windows 10 22H2 を努力目標。
- 言語/規格: C++20、C++/WinRT。**C++/CX (`^`, `ref new`) は使用禁止**。
- UI 言語: ja-JP を一次、en-US を二次(`.resw` によるリソース分離)。
- ビルド: Visual Studio 2026 (v18) + MSBuild(`.vcxproj`)、ツールセット v145。CMake は使わない(WinUI 3 のツールチェーンと相性が悪いため)。→ `docs/decisions.md` D-010

---

## 2. スコープ

### v1.0 でやること

- 複数画像ファイルの読み込み(ファイルピッカー / ドラッグ&ドロップ)
- 出力フォーマット・品質・リサイズ指定
- バッチ変換(進捗表示・キャンセル可能)
- 出力先フォルダ指定、命名規則(元名維持 / 連番)
- 変換結果の一覧表示(成功 / 失敗 / スキップ)
- 設定の永続化(直近の出力先、出力フォーマット、品質)
- 日本語 UI、キーボード操作完結、ハイコントラスト対応

### v1.0 でやらないこと(明示的に対象外)

- 画像編集(トリミング、回転以外の補正、フィルタ)
- RAW 現像
- PDF 入出力(それは Utsushi の担当)
- クラウド連携・テレメトリ・自動更新
- 独自コーデックの実装、libwebp / libavif 等の外部ライブラリ導入
- CLI サブコマンド(v1.1 以降で検討)

---

## 3. アーキテクチャ

```
Katachi/
├── Katachi.Core/          # 静的ライブラリ。XAML 依存ゼロ。テスト対象。
│   ├── ImageFormat.h/.cpp        # フォーマット定義と Encoder GUID の対応
│   ├── ConversionOptions.h       # 変換パラメータ(値型)
│   ├── ConversionResult.h        # 結果(成否・理由・出力パス)
│   ├── ImageConverter.h/.cpp     # 単一ファイル変換
│   ├── BatchConverter.h/.cpp     # 複数ファイル・進捗・キャンセル
│   ├── OutputNamer.h/.cpp        # 出力ファイル名の決定と衝突回避
│   └── FormatProbe.h/.cpp        # 実行環境で利用可能なコーデックの判定
├── Katachi.Tests/         # Catch2。Core のみをテストする。
├── Katachi.App/           # WinUI 3 デスクトップアプリ
│   ├── App.xaml/.h/.cpp
│   ├── MainWindow.xaml/.h/.cpp
│   ├── ViewModels/
│   ├── Views/
│   ├── Converters/               # XAML の IValueConverter 群
│   └── Strings/{ja-JP,en-US}/Resources.resw
├── docs/
└── CLAUDE.md
```

### 依存の方向(不可侵)

```
Katachi.App  ──→  Katachi.Core
Katachi.Tests ──→ Katachi.Core
Katachi.Core  ──→  (Windows SDK / C++/WinRT のみ)
```

- `Katachi.Core` から `Microsoft.UI.Xaml.*` を include したら **設計違反**。即座に指摘して修正すること。
- `Katachi.Core` は `Windows::Storage`・`Windows::Graphics::Imaging`・`Windows::Foundation` に依存してよい。

---

## 4. 仕様

### 4.1 対応フォーマット

デコードもエンコードも `Windows.Graphics.Imaging`(WIC ラッパー)に委ねる。**ハードコードした固定表は持たず、起動時に `FormatProbe` で実機の対応状況を問い合わせる。**

| フォーマット | 入力 | 出力 | 備考 |
|---|---|---|---|
| PNG | ○ | ○ | `BitmapEncoder::PngEncoderId()` |
| JPEG | ○ | ○ | 品質パラメータ `ImageQuality` (0.0–1.0) |
| BMP | ○ | ○ | |
| GIF | ○ | ○ | 出力は 1 フレーム目のみ(v1.0) |
| TIFF | ○ | ○ | 圧縮方式は既定に任せる |
| JPEG XR | ○ | ○ | |
| HEIF/HEIC | ○ | △ | OS の HEIF 拡張機能に依存。未導入なら選択肢から除外 |
| WebP | ○ | **×** | WIC に WebP エンコーダは存在しない。UI の出力候補に出さないこと |
| AVIF | △ | × | OS 拡張機能があればデコードのみ |

- 未対応フォーマットを出力候補に出してしまうことが最大の UX 事故。`FormatProbe` の結果のみを出力候補にバインドする。
- `FormatProbe` は `BitmapDecoder::GetDecoderInformationEnumerator()` / `BitmapEncoder::GetEncoderInformationEnumerator()` を用いて実装する。

### 4.2 変換パイプライン

```
StorageFile
  → OpenAsync(FileAccessMode::Read)
  → BitmapDecoder::CreateAsync(stream)
  → (メタデータ保持が必要かつ同一フォーマット系なら CreateForTranscodingAsync)
  → GetSoftwareBitmapAsync()
  → [任意] リサイズ / 回転 (BitmapTransform)
  → BitmapEncoder::CreateAsync(encoderId, outStream, propertySet)
  → SetSoftwareBitmap()
  → FlushAsync()
```

- 品質指定は `BitmapPropertySet` に `ImageQuality`(`float`)を入れて `CreateAsync` に渡す。
- リサイズは `BitmapTransform` の `ScaledWidth` / `ScaledHeight` + `InterpolationMode::Fant`。アスペクト比は既定で維持。
- **EXIF 方向**: デコード時に `BitmapDecoder` の `ExifOrientationMode::RespectExifOrientation` を使い、ピクセルを正しい向きに焼き込む。出力側では向きタグを付けない(二重回転の防止)。
- アルファチャンネルを持つ入力を JPEG 等に出力する場合、背景色(既定は白)で合成する。この挙動は `ConversionOptions::AlphaBackground` で指定可能にする。

### 4.3 バッチ変換

- `BatchConverter::ConvertAsync(files, options, progress)` は `winrt::Windows::Foundation::IAsyncAction` を返し、進捗は `std::function<void(BatchProgress const&)>` で通知する。**`IAsyncActionWithProgress<BatchProgress>` は使わない**(Core に `.idl` と WinRT 投影を持ち込まないため)。進捗コールバックはバックグラウンドスレッドから呼ばれる。UI スレッドへのマーシャリングは App 側の責務とする。→ `docs/decisions.md` D-009
- キャンセルは `co_await winrt::get_cancellation_token()` で取得し、各ファイルの開始前にチェックする。**ファイル書き込みの途中では中断しない**(中途半端な出力ファイルを残さない)。
- 1 ファイルの失敗はバッチ全体を止めない。`ConversionResult` に理由を記録して続行する。
- 同時実行数は既定 1(逐次)。並列化は v1.1 以降の検討事項とし、v1.0 では入れない。

### 4.4 出力ファイル名

- 既定: `元のファイル名.新拡張子` を出力先フォルダに。
- 衝突時の方針は `OutputNamer` に集約する: `Overwrite` / `Rename`(` (2)` を付与)/ `Skip`。既定は `Rename`。
- 入力と出力が同一パスに解決される場合は **必ず Skip** し、理由を結果に記録する。

### 4.5 UI

- `MainWindow` は上下 2 分割: 上=ファイル一覧(`ListView`)、下=変換設定 + 実行ボタン。
- ドラッグ&ドロップ受け入れ(`AllowDrop`, `DragOver`, `Drop`)。フォルダがドロップされた場合は直下の対応ファイルのみを取り込む(再帰しない)。
- 変換中はファイル一覧を編集不可にし、`ProgressBar` と「キャンセル」ボタンを表示する。
- 結果は行ごとにアイコン + 短い日本語メッセージ。詳細は `InfoBar` またはツールチップに。
- ファイルピッカーは `Microsoft.Windows.Storage.Pickers`(Windows App SDK 2.3 に存在を確認済み)を使う。`WindowId` を直接渡せるため、`IWindowNative` / `IInitializeWithWindow` による HWND 注入は **不要**。したがって `PickerHelper` も作らない。→ `docs/decisions.md` D-007

### 4.6 エラー処理

- `Katachi.Core` は例外を投げない設計を基本とし、**失敗は `ConversionResult` で返す**。
- `winrt::hresult_error` は Core の境界で捕捉し、`ConversionErrorKind` に分類して変換する:
  `FileNotFound` / `AccessDenied` / `UnsupportedFormat` / `CorruptedInput` / `OutOfMemory` / `DiskFull` / `Cancelled` / `Unknown`
- HRESULT の生値をユーザーに見せない。ただしログには残す。
- UI 層では `ConversionErrorKind` を `.resw` の文字列にマップする。エラーメッセージを C++ 内にリテラルで書かない。

### 4.7 設定の永続化

- `Microsoft::Windows::Storage::ApplicationData::GetDefault().LocalSettings()` を使う。**`Windows::Storage::ApplicationData::Current()` は使わない**(非パッケージ構成では例外を投げる)。レジストリ・独自 INI も使わない。
- 保存項目: 最終出力フォルダ(パス文字列)、既定出力フォーマット、JPEG 品質、衝突時の方針、ウィンドウサイズ。
- `StorageApplicationPermissions::FutureAccessList` は非パッケージ構成に等価物がないため使わない。非パッケージなら通常のファイルアクセス権があるので、出力先はパス文字列で保存してよい。→ `docs/decisions.md` D-008

### 4.8 アクセシビリティ(必須要件・後回し禁止)

- すべての操作がキーボードのみで完結すること。Tab 順序を明示的に設定する。
- すべてのインタラクティブ要素に `AutomationProperties.Name` を付与する。
- ハイコントラストテーマで判読可能であること。色のみで状態(成功/失敗)を表現しない。必ずアイコンかテキストを併用する。
- `UISettings::AnimationsEnabled()` が false のときはアニメーションを無効化する。
- フォントサイズは固定 px にせず、テーマリソースの `TextStyle` を使う。

---

## 5. TDD 方針

### 対象と手順

- テストフレームワークは **Catch2 v3.15.3**。公式リリースの amalgamated ソース(`catch_amalgamated.hpp` / `.cpp`)を `Katachi.Tests/third_party/catch2/` に同梱する。**vcpkg も NuGet も使わない**(Catch2 に NuGet パッケージは存在しない)。→ `docs/decisions.md` D-011
- `catch_amalgamated.cpp` のコンパイル時は `CATCH_AMALGAMATED_CUSTOM_MAIN` を定義する。Catch2 既定の `wmain` と衝突するため。
- テスト対象は `Katachi.Core` のみ。XAML/ViewModel の UI テストは v1.0 では書かない。
- **Red → Green → Refactor を必ずこの順で行う。** 実装を先に書かない。
- テストの `main` では `winrt::init_apartment(winrt::apartment_type::multi_threaded)` を呼ぶこと。

### 必ずテストで固定する振る舞い

1. `OutputNamer`: 衝突時の 3 方針、入出力同一パスの検出、拡張子の付け替え、既存の `(2)` を含む名前の扱い
2. `ImageFormat`: フォーマット ↔ EncoderId の相互変換、未知拡張子の扱い
3. `FormatProbe`: 出力候補に WebP が含まれないこと
4. `ConversionOptions`: リサイズ寸法の計算(アスペクト維持、片側のみ指定、0 や負値の拒否)
5. `ImageConverter`: 各対応フォーマットへの変換が成功し、出力が再デコード可能であること
6. `ImageConverter`: 破損ファイル・0 バイトファイル・拡張子偽装ファイルで例外を漏らさず `ConversionResult` を返すこと
7. `BatchConverter`: 1 件失敗しても残りが処理されること、進捗が単調増加すること
8. `BatchConverter`: キャンセル後に部分出力ファイルが残らないこと

### テスト用フィクスチャ

- `Katachi.Tests/fixtures/` に最小サイズのサンプル画像を置く。**巨大なバイナリをリポジトリに入れない**(1 ファイル 50KB 以内)。
- 必要な画像はテスト内で `BitmapEncoder` を使って生成してもよい。むしろそちらを優先する。

---

## 6. 制約(遵守事項・禁止事項)

### スレッドと非同期

- XAML オブジェクトへの触れる操作は必ず UI スレッド。`co_await winrt::resume_foreground(DispatcherQueue())` で戻る。
- 重い処理の前に `co_await winrt::resume_background()`。**UI スレッドで `.get()` を呼ばない**(デッドロックする)。
- `co_await` を跨ぐ場合、`this` の生存を `auto lifetime = get_strong();` で保証する。
- Fire-and-forget コルーチン(`winrt::fire_and_forget`)は例外を握り潰すため、UI イベントハンドラ以外では使わない。使う場合は内部で try/catch する。

### コーディング規約

- 名前空間: `Katachi::Core`(実装)、`winrt::Katachi::App`(WinRT 型)
- クラス名 `PascalCase`、メソッド `PascalCase`、ローカル変数 `camelCase`、メンバ変数 `m_camelCase`
- ヘッダは `#pragma once`
- `auto` は右辺で型が明白なときのみ。`winrt::hstring` と `std::wstring` の変換は境界で明示的に行う
- 1 関数 50 行以内。超えたら分割を提案すること
- `using namespace` をヘッダに書かない

### 禁止事項

- 外部の画像処理ライブラリ(OpenCV, libpng, libwebp, ImageMagick, stb_image 等)の導入
- Qt / MFC / WPF / WinForms のコードや概念の持ち込み
- テレメトリ、ネットワーク通信、自動更新機構
- `catch (...)` による沈黙(最低限ログを残す)
- ユーザーの入力ファイルの上書き・削除(明示的な `Overwrite` 指定がある場合を除く)
- コミットせずに大量のファイルを変更したまま次の作業に進むこと

### Git

- コミットメッセージは Conventional Commits(`feat:` `fix:` `test:` `refactor:` `docs:` `chore:`)。本文は日本語でよい。
- 1 コミット 1 論点。テストと実装は同じコミットに含めてよい。
- `main` に直接 push しない。`feature/*` ブランチを切る。

---

## 7. 受け入れ基準(v1.0)

以下がすべて満たされたとき v1.0 とする。

- [ ] `Katachi.Tests` が全パスし、`Katachi.Core` のカバレッジが行ベースで 80% 以上
- [ ] `Katachi.Core` が `Microsoft.UI.Xaml.*` に一切依存していない(include の grep で確認)
- [ ] PNG / JPEG / BMP / GIF / TIFF / JPEG XR の相互変換が実機で成功する
- [ ] WebP を **入力** に取れ、**出力候補には現れない**
- [ ] 100 ファイルのバッチ変換中に UI が応答し続ける(フリーズしない)
- [ ] バッチ変換のキャンセル後、出力フォルダに不完全なファイルが 1 つも残らない
- [ ] 破損 JPEG / 0 バイトファイル / 拡張子偽装ファイルを投入してもクラッシュせず、日本語のエラー理由が表示される
- [ ] マウスを一切使わずに「ファイル追加 → 設定 → 実行 → 結果確認」まで到達できる
- [ ] ハイコントラスト(黒・白の両方)で全画面が判読可能
- [ ] Windows App SDK 自己完結配置(`WindowsAppSDKSelfContained=true`)でビルドした exe が、Windows App SDK 未インストールのクリーン環境で起動する
- [ ] `README.md` に対応フォーマット表とビルド手順が記載されている
- [ ] LICENSE が確定し、サードパーティ通知(`THIRD-PARTY-NOTICES.md`)がある

---

## 8. ビルド・実行

依存関係の事前導入は不要。clone 直後にそのままビルドできる(Catch2 は同梱、Core / Tests は NuGet 不使用)。

```powershell
# msbuild は VS2026 のものを使う
$msbuild = "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe"

# ビルド
& $msbuild Katachi.sln /p:Configuration=Debug /p:Platform=x64 /restore

# テスト
.\x64\Debug\Katachi.Tests.exe

# リリースビルド(自己完結)
& $msbuild Katachi.sln /p:Configuration=Release /p:Platform=x64 `
  /p:WindowsAppSDKSelfContained=true /p:WindowsPackageType=None /restore
```

### Core が XAML に依存していないことの確認(§7 の受け入れ基準)

```powershell
Get-ChildItem Katachi.Core -Recurse -Include *.h,*.cpp |
  Select-String -Pattern '^\s*#\s*include.*Microsoft[./]UI[./]Xaml'
```

何も出力されなければ合格。コメント中の言及を拾わないよう `#include` 行に限定している。

---

## 9. Claude Code への作業指示

### 進め方

1. **1 回のセッションで 1 つの論点だけ扱う。** 複数の設計変更を同時に提案しない。
2. 実装前に「これから何を作るか」を **3 行以内** で述べる。長い計画書は不要。
3. テストを先に書き、失敗を確認してから実装する。
4. 完了したら「何ができるようになったか」を 1 行で述べる。

### 報告の形式

**結論を先に書く。** 経緯・試行錯誤の説明は求められたときだけ。

```
結論: OutputNamer の衝突回避を実装した。テスト 7 件パス。
補足: 既存の "(2)" を含むファイル名は "(3)" になる。仕様として妥当か確認してほしい。
```

### 判断を仰ぐべき場面

以下は **勝手に決めずに質問する**:

- 外部ライブラリを追加したくなったとき(原則禁止だが、代替が本当に無い場合)
- 「4. 仕様」に書かれていない挙動を実装する必要が生じたとき
- パフォーマンスのために設計上の分離(Core と App)を崩したくなったとき
- Qt 版 Katachi の実装を参照したくなったとき(**必ず質問。ライセンス問題**)
- スコープ外(2. 参照)の機能が必要に思えたとき

### 避けてほしいこと

- 「念のため」の防御的コードの大量追加
- 依頼していないリファクタリングの同時実行
- 長い解説の後に結論を置く構成
- 一度に 5 ファイル以上の新規作成

---

## 10. 決定事項

| # | 項目 | 決定 | 状態 | 記録 |
|---|---|---|---|---|
| 1 | ライセンス | MIT(Qt 版のコードを一切使わない前提) | 確定 | D-001 |
| 2 | リポジトリ / プロダクト名 | `Katachi.Win` / 表示名「Katachi」 | 確定 | D-002 |
| 3 | 配布形態 | 非パッケージ + 自己完結 exe(ポータブル) | 確定 | D-003 |
| 4 | 最低対応 OS | Windows 11 22H2(Windows 10 22H2 は努力目標) | 確定 | D-004 |
| 5 | Windows App SDK バージョン | 2.3.1 | 確定 | D-005 |
| 6 | Qt 版 Katachi との関係の明示 | README に「同一作者による独立実装」と記載 | 確定 | D-006 |
| 7 | ファイルピッカー | `Microsoft.Windows.Storage.Pickers`(§4.5 改訂) | 確定 | D-007 |
| 8 | 設定の永続化 | `Microsoft.Windows.Storage.ApplicationData`(§4.7 改訂) | 確定 | D-008 |
| 9 | バッチ進捗の API | `IAsyncAction` + コールバック(§4.3 改訂) | 確定 | D-009 |
| 10 | ビルド環境 | Visual Studio 2026 (v18) / v145(§1 改訂) | 確定 | D-010 |

新たに判断が必要になったらこの表に行を追加し、`docs/decisions.md` に理由を 3 行で残すこと。
