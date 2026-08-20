# 受け入れ基準の確認 (CLAUDE.md §7)

v1.0 の受け入れ基準を「自動で確認できるもの」と「実機で人が見るもの」に分けて記録する。
自動の欄はコマンドを実行すれば再現できる。手動の欄はリリース前に上から順に潰す。

## 自動で確認できるもの

最終確認: 2026-08-20 / テスト 124 ケース・966 アサーション全パス。

```powershell
$msbuild = "C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe"
& $msbuild Katachi.sln /p:Configuration=Debug /p:Platform=x64 /restore
.\x64\Debug\Katachi.Tests.exe
```

| # | 受け入れ基準 | 確認方法 | 結果 |
|---|---|---|---|
| A-1 | `Katachi.Tests` が全パス | 上のコマンド | ○ 124 ケース |
| A-2 | `Katachi.Core` の行カバレッジ 80% 以上 | [coverage.md](coverage.md) の手順 | ○ 99.22% |
| A-3 | `Katachi.Core` が `Microsoft.UI.Xaml.*` に非依存 | 下の grep | ○ 出力なし |
| A-4 | PNG / JPEG / BMP / GIF / TIFF / JPEG XR の相互変換 | `ImageConverterTests`「対応フォーマット同士を相互に変換できる」(36 通り) | ○ |
| A-5 | WebP が出力候補に現れない | `FormatProbeTests` / `ImageFormatTests` | ○ |
| A-6 | 100 ファイルのバッチが全件通る | `BatchConverterTests`「100 件のバッチを全件変換する」 | ○ |
| A-7 | 変換中に呼び出し側のスレッドが塞がらない | `BatchConverterTests`「変換は呼び出し側のスレッドを塞がない」 | ○ |
| A-8 | キャンセル後に不完全な出力が残らない | `BatchConverterTests` のキャンセル 2 ケース | ○ |
| A-9 | 破損 / 0 バイト / 拡張子偽装でクラッシュしない | `ImageConverterTests` 4 ケース + `BatchConverterTests`「壊れた入力が混ざっても…」 | ○ |
| A-10 | README に対応フォーマット表とビルド手順 | 目視 | ○ |
| A-11 | LICENSE と THIRD-PARTY-NOTICES.md がある | 目視 | ○ |

```powershell
# A-3: 何も出力されなければ合格
Get-ChildItem Katachi.Core -Recurse -Include *.h,*.cpp |
  Select-String -Pattern '^\s*#\s*include.*Microsoft[./]UI[./]Xaml'
```

A-6 から A-9 は `Katachi.Core` の振る舞いであって、UI の振る舞いではない。
画面が実際に応答し続けるか、理由が日本語で出るかは M-1 / M-3 で人が見る。

## 手動で確認するもの

`x64\Release\Katachi.App\Katachi.App.exe`(自己完結ビルド)で確認する。

```powershell
& $msbuild Katachi.sln /p:Configuration=Release /p:Platform=x64 `
  /p:WindowsAppSDKSelfContained=true /p:WindowsPackageType=None /restore
```

### M-1 100 ファイルのバッチ中に UI が応答し続ける

- [ ] 画像 100 枚をまとめてドラッグ&ドロップし、一覧に 100 行載る
- [ ] 変換中に `ProgressBar` が進み、`n / 100 件` の表示が更新される
- [ ] 変換中にウィンドウのサイズ変更・一覧のスクロールができる(固まらない)
- [ ] 変換中は一覧と設定が操作できない状態になっている
- [ ] 変換中に Tab で「キャンセル」まで移動できる

### M-2 キャンセル後に不完全なファイルが 1 つも残らない

- [ ] 100 枚のバッチを開始し、途中で「キャンセル」を押す
- [ ] 出力フォルダのファイル数が、一覧で完了になった行数と一致する
- [ ] 出力フォルダの全ファイルがエクスプローラーのプレビューで開ける
- [ ] 中断された行が「未処理」のまま残っている(失敗として記録されていない)

### M-3 壊れた入力で日本語の理由が出る

用意:

```powershell
$d = "$env:TEMP\katachi-bad"; New-Item -ItemType Directory -Force $d | Out-Null
New-Item -ItemType File "$d\empty.jpg" -Force | Out-Null                      # 0 バイト
[IO.File]::WriteAllBytes("$d\broken.jpg", [byte[]](0xFF,0xD8,0xFF,0xE0,0,0))  # 途中で切れた JPEG
Copy-Item <任意の PNG> "$d\fake.jpg"                                          # 拡張子偽装
```

- [ ] 3 つを投入して変換してもアプリが落ちない
- [ ] `empty.jpg` / `broken.jpg` の行に日本語の理由が出る
- [ ] HRESULT の生値(`0x8007...` のような文字列)が画面に出ていない
- [ ] `fake.jpg` は中身に従って変換され、成功として表示される

### M-4 WebP を入力に取れ、出力候補には現れない

- [ ] 出力フォーマットの一覧に WebP が無い
- [ ] 実物の `.webp` をドロップすると一覧に載る
- [ ] `.webp` を PNG へ変換して成功する

> 自動テストで押さえられないのは 2 番目と 3 番目。WIC に WebP エンコーダが無く、
> テスト用の `.webp` をコードで生成できないため。

### M-5 マウスを一切使わずに一周できる

- [ ] Tab の順序が 一覧 → 追加 → 削除 → クリア → 出力フォーマット → 品質 →
      幅 → 高さ → 比率維持 → 参照 → 同名時 → 命名規則 → プレフィックス →
      変換 → キャンセル の順になっている
- [ ] ファイルピッカーとフォルダピッカーをキーボードだけで操作して閉じられる
- [ ] 「追加 → 設定 → 実行 → 結果確認」までマウスに触れずに到達できる
- [ ] ナレーターで各コントロールの名前が読み上げられる

### M-6 ハイコントラストで判読できる

設定 > アクセシビリティ > コントラストテーマ で切り替える。

- [ ] 「夜空」(黒)で全ての文言・枠線・アイコンが判読できる
- [ ] 「砂漠」(白)で同上
- [ ] 成功 / 失敗 / スキップが色だけでなくアイコンと文言で区別できる

### M-7 Windows App SDK 未導入の環境で起動する

- [ ] `x64\Release\Katachi.App\` から `.pdb` を除いてコピーする(約 108 MB)
- [ ] Windows App SDK を入れていない環境(Windows Sandbox など)で起動する
- [ ] その環境で 1 件の変換が最後まで通る

> 開発機には Windows App SDK が入っているため、同梱 DLL が効いているかを
> 開発機では判定できない。必ず別環境で確認する。

## 任意(§7 には無いが §4.8 / §1 の要件)

- [ ] システムのアニメーションを切ると一覧のアニメーションが止まる
- [ ] 表示言語を英語にすると en-US のリソースで表示される
- [ ] ウィンドウサイズ・出力先・フォーマット・品質・命名規則が再起動後も残る
- [ ] 画面が低いときは変換設定がスクロールし、「変換する」の行が常に見えている (D-033)
- [ ] タスクバーと exe のプロパティにアイコンとバージョン情報 (1.0.0.0) が出る (D-034)
