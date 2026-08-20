# 概要

<!-- 何を変えたかを 3 行以内で。関連する Issue があれば "Closes #123" と書いてください。 -->

## 確認したこと

- [ ] `Katachi.Tests` が全パスする(`.\x64\Debug\Katachi.Tests.exe`)
- [ ] `Katachi.Core` を変えた場合、先にテストを書いて失敗を確認した
- [ ] `Katachi.Core` から `Microsoft.UI.Xaml.*` を include していない
- [ ] 外部の画像処理ライブラリを追加していない
- [ ] Qt 版 Katachi のソースを参照・複製していない
- [ ] UI に出る文言を C++ のリテラルに書かず `.resw` に置いた(UI を変えた場合)
- [ ] `.idl` / `.rc` を触った場合、UTF-8 BOM 付きで保存されている

## 仕様に無い判断をした場合

<!-- `docs/decisions.md` に追記した項目番号(D-0xx)と、決めた理由を 1 行で。 -->
