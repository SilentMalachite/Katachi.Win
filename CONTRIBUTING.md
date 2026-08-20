# 貢献の手引き

Katachi for Windows への貢献を歓迎します。単独開発のプロジェクトなので、
大きな変更を書き始める前に Issue で相談していただけると無駄がありません。

## 開発環境

追加の導入物はありません。clone 直後にそのままビルドできます。

- Visual Studio 2026 (v18) / MSVC v145
- Windows SDK 10.0.26100.0
- Windows 11 22H2 以降(Windows 10 22H2 は努力目標)

```powershell
$msbuild = "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe"
& $msbuild Katachi.sln /p:Configuration=Debug /p:Platform=x64 /restore
.\x64\Debug\Katachi.Tests.exe
```

Catch2 は `Katachi.Tests/third_party/catch2/` に同梱しています。vcpkg も NuGet も使いません。

## 守ってほしいこと

### 1. Qt 版 Katachi のソースを参照しない

本リポジトリは [Qt 版 Katachi](https://github.com/SilentMalachite/Katachi)(GPLv3)の
**再実装であって移植ではありません**。Qt 版のコードを 1 行でも複製・翻案すると、
本リポジトリは GPLv3 の派生物になり、MIT で配布できなくなります。

仕様と UI の考え方だけを参照してください。判断に迷ったら、実装せずに Issue で質問してください。

### 2. 変換ロジックは `Katachi.Core` に置く

依存の方向は一方向です。逆流させないでください。

```
Katachi.App   ──→  Katachi.Core
Katachi.Tests ──→  Katachi.Core
Katachi.Core  ──→  (Windows SDK / C++/WinRT のみ)
```

`Katachi.Core` から `Microsoft.UI.Xaml.*` を include したら設計違反です。次のコマンドで確認できます
(何も出力されなければ合格)。

```powershell
Get-ChildItem Katachi.Core -Recurse -Include *.h,*.cpp |
  Select-String -Pattern '^\s*#\s*include.*Microsoft[./]UI[./]Xaml'
```

### 3. テストを先に書く

`Katachi.Core` の変更は Red → Green → Refactor の順で進めてください。
テストは Catch2 で `Katachi.Tests/` に置きます。XAML / ViewModel の UI テストは書きません。

行カバレッジは 80% 以上を維持します。測り方は [docs/coverage.md](docs/coverage.md) にあります。

### 4. 外部の画像ライブラリを入れない

OpenCV / libpng / libwebp / ImageMagick / stb_image などは導入しません。
デコードもエンコードも Windows App SDK の `Windows.Graphics.Imaging`(WIC)に委ねます。
そのため WebP の**出力**は原理的にできません(WIC に WebP エンコーダが存在しないため)。

## コーディング規約

- C++20 / C++/WinRT。**C++/CX(`^`, `ref new`)は使用禁止**
- 名前空間: `Katachi::Core`(実装)、`winrt::Katachi::App`(WinRT 型)
- クラス名とメソッドは `PascalCase`、ローカル変数は `camelCase`、メンバ変数は `m_camelCase`
- ヘッダは `#pragma once`。ヘッダに `using namespace` を書かない
- 1 関数 50 行以内
- UI に出る文言は C++ のリテラルに書かず `.resw` に置く
- **`.idl` と `.rc` は UTF-8 BOM 付きで保存する**。BOM が無いと日本語コメントが CP932 として
  解釈され、直後の宣言が読み飛ばされます(`docs/decisions.md` D-030 / D-034)
- C++ ソースは `/utf-8` 指定があるため BOM 不要です

## コミットとプルリクエスト

- コミットメッセージは [Conventional Commits](https://www.conventionalcommits.org/ja/v1.0.0/)
  (`feat:` `fix:` `test:` `refactor:` `docs:` `chore:`)。本文は日本語で構いません
- 1 コミット 1 論点。テストと実装は同じコミットに含めて構いません
- `main` に直接 push せず、`feature/*` ブランチから PR を出してください
- 仕様に無い挙動を決めたときは `docs/decisions.md` に理由を 3 行で追記してください

## 行動規範

[CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md) に従ってください。
