# Katachi for Windows

画像フォーマットを一括変換する Windows 用のデスクトップアプリです。
Windows App SDK の `Windows.Graphics.Imaging`(WIC)だけを使い、外部の画像処理ライブラリには依存しません。

- 複数ファイルの読み込み(ファイルピッカー / ドラッグ&ドロップ)
- 出力フォーマット・画質・リサイズの指定
- バッチ変換(進捗表示・キャンセル可能)
- 出力先フォルダと同名ファイルの扱い(上書き / 別名 / スキップ)の指定
- 出力ファイル名の付け方(元の名前を使う / 元の名前 + 連番)の指定
- 日本語 UI、キーボード操作のみで完結

![Katachi の画面](docs/screenshot.png)

## Qt 版 Katachi との関係

既存の [Katachi](https://github.com/SilentMalachite/Katachi)(Qt6 / GPLv3)と **同一作者による独立実装** です。
移植ではありません。Qt 版のソースコードは一切参照・複製しておらず、仕様と UI の考え方のみを引き継いでいます。
そのため本リポジトリは MIT ライセンスで配布します。

## 対応フォーマット

対応表はハードコードせず、起動時に実行環境の WIC へ問い合わせます。
下表は Windows 11 22H2 の標準構成での想定です。実際に選べる出力フォーマットは、その環境で
エンコーダが見つかったものだけになります。

| フォーマット | 入力 | 出力 | 備考 |
|---|:---:|:---:|---|
| PNG | ○ | ○ | |
| JPEG | ○ | ○ | 画質を 1–100 で指定できる |
| BMP | ○ | ○ | |
| GIF | ○ | ○ | 出力は 1 フレーム目のみ |
| TIFF | ○ | ○ | 圧縮方式は WIC の既定に任せる |
| JPEG XR | ○ | ○ | 画質を指定できる |
| HEIF / HEIC | ○ | △ | OS の HEIF 拡張機能が必要。無ければ候補に出ない |
| WebP | ○ | × | WIC に WebP エンコーダが存在しない |
| AVIF | △ | × | OS の AVIF 拡張機能があればデコードのみ |

- 入力の拡張子は別名も受け付けます(`.jpg` / `.jpeg` / `.jpe` / `.jfif`、`.tif` / `.tiff` など)。
- 出力の拡張子は 1 つに固定します(JPEG は `.jpg`、TIFF は `.tiff`、JPEG XR は `.jxr`、HEIF は `.heic`)。
- 連番を選ぶと `元の名前_001.拡張子` になります。番号は追加した順に 1 から振られ、任意のプレフィックスを頭に付けられます。
- 中身と拡張子が食い違うファイルは、中身に従って変換します。
- EXIF の向きはピクセルに焼き込み、出力側に向きタグは付けません(二重回転の防止)。
- アルファを持たないフォーマットへ出力するときは、背景色(既定は白)と合成します。

## 動作環境

- Windows 11 22H2 以降(Windows 10 22H2 は努力目標で、実機検証はしていません)
- x64
- Windows App SDK のランタイムは同梱するため、別途インストールは不要です

## ビルド

依存関係の事前導入は不要です。clone 直後にそのままビルドできます
(Catch2 はリポジトリに同梱、NuGet パッケージは `/restore` が自動で取得します)。

必要なもの:

- Visual Studio 2026 (v18) / MSVC v145
- Windows SDK 10.0.26100.0

```powershell
$msbuild = "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe"
& $msbuild Katachi.sln /p:Configuration=Debug /p:Platform=x64 /restore
```

テストの実行:

```powershell
.\x64\Debug\Katachi.Tests.exe
```

リリースビルド(非パッケージ・自己完結):

```powershell
& $msbuild Katachi.sln /p:Configuration=Release /p:Platform=x64 /p:WindowsAppSDKSelfContained=true /p:WindowsPackageType=None /restore
```

出来上がった `x64\Release\Katachi.App\` をフォルダごと配布します。
Windows App SDK のランタイムを同梱するため約 108 MB になります(`.pdb` は配布に含めません)。

## 構成

```
Katachi.Core/   変換ロジック。XAML に依存しない静的ライブラリ。テストの対象はここだけ。
Katachi.Tests/  Catch2 による Katachi.Core のテスト。
Katachi.App/    WinUI 3 のデスクトップアプリ。Core を呼ぶだけの薄い層。
docs/           設計判断の記録、受け入れ基準、カバレッジの測り方、画面写真。
```

依存の方向は `Katachi.App → Katachi.Core`、`Katachi.Tests → Katachi.Core` の一方向だけです。
`Katachi.Core` は Windows SDK と C++/WinRT にしか依存しません。

## 貢献

不具合の報告や提案は Issue へどうぞ。手を動かす前に
[CONTRIBUTING.md](CONTRIBUTING.md) を読んでください。ビルド要件、テストの書き方、
守ってほしい設計上の制約(とくに Qt 版のコードを参照しないこと)をまとめています。

- 変更履歴: [CHANGELOG.md](CHANGELOG.md)
- 設計判断の記録: [docs/decisions.md](docs/decisions.md)
- 受け入れ基準の確認状況: [docs/acceptance.md](docs/acceptance.md)
- 脆弱性の報告: [SECURITY.md](SECURITY.md)(公開の Issue には書かないでください)
- 行動規範: [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md)

## ライセンス

MIT License。詳細は [LICENSE](LICENSE) を参照してください。
同梱物の権利表示は [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) にあります。
