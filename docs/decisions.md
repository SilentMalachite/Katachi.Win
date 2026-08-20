# 設計判断の記録

各項目は理由を 3 行で記す(CLAUDE.md §10 の指示による)。
新しい判断は末尾に追記し、既存の項目は書き換えずに「改訂」として別項目を立てる。

---

## D-001 ライセンスは MIT とする

- 既存 Katachi(Qt6)は GPLv3 だが、本リポジトリはコードを一切参照しない再実装である。
- 依存先は Windows SDK / Windows App SDK / C++/WinRT のみで、コピーレフトの伝播源がない。
- 単独開発の小規模ツールであり、利用側に制約を課す理由がない。

## D-002 リポジトリ名は Katachi.Win、表示名は「Katachi」

- 既に `Katachi` という同名リポジトリ(Qt 版)が存在するため、リポジトリ名としては使えない。
- 実ディレクトリが `Katachi.Win` であり、これに合わせるのが摩擦が最も少ない。
- `.Win` サフィックスはリポジトリ識別子であって製品名ではないため、UI 上の表示名は「Katachi」のままとする。

## D-003 配布形態は非パッケージ + 自己完結 exe(ポータブル)

- 署名と MSIX 配布のコストを、単独開発の v1.0 段階で払う価値がない。
- `WindowsAppSDKSelfContained=true` により、ランタイム未導入の環境でも起動できる。
- 代償として `ApplicationData` / `FutureAccessList` が使えないため D-008 で対処する。

## D-004 最低対応 OS は Windows 11 22H2、Windows 10 22H2 は努力目標

- 画像コーデックは OS 側の WIC に完全に依存するため、古い OS ほど対応表が痩せる。
- Windows App SDK 2.3 の動作要件が Windows 10 1809 以降であり、22H2 なら余裕がある。
- Windows 10 は実機検証を保証しない、という意味での「努力目標」とする。

## D-005 Windows App SDK は 2.3.1 を使う

- 着手時点(2026-08)でローカルに解決済みの最新安定版が 2.3.1 である。
- `Microsoft.Windows.Storage.Pickers` と非パッケージ版 `ApplicationData` が含まれ、D-007 / D-008 の前提になる。
- バージョンは `.vcxproj` に固定し、暗黙のアップグレードを起こさない。

## D-006 Qt 版 Katachi との関係を README に明記する

- 「同一作者による独立実装」であることを書き、移植と誤解されるのを防ぐ。
- ライセンスが GPLv3 から MIT に変わる根拠が読み手に伝わる必要がある。
- Qt 版のソースは参照しない旨も併記し、判断の記録として残す。

---

## D-007 ファイルピッカーは Microsoft.Windows.Storage.Pickers を使う(CLAUDE.md §4.5 の改訂)

- 採用した Windows App SDK 2.3.5 の winmd に当該名前空間の存在を確認した。
- `WindowId` を直接受け取るため、`IWindowNative` / `IInitializeWithWindow` による HWND 注入が不要になる。
- COM インターフェイスの手当てが消えることで、当初想定していた `PickerHelper` の存在理由もなくなる。

## D-008 設定の永続化は Microsoft.Windows.Storage.ApplicationData を使う(CLAUDE.md §4.7 の改訂)

- D-003 の非パッケージ構成では `Windows::Storage::ApplicationData::Current()` が例外を投げる。
- Windows App SDK の `ApplicationData::GetDefault()` は非パッケージでも動作し、同等の `LocalSettings` を提供する。
- `StorageApplicationPermissions::FutureAccessList` には非パッケージ向けの等価物がないが、非パッケージなら通常のファイルアクセス権があるため出力先はパス文字列で保存する。

## D-009 BatchConverter の進捗はコールバックで返す(CLAUDE.md §4.3 の改訂)

- `IAsyncActionWithProgress<BatchProgress>` を成立させるには `BatchProgress` を WinRT 型として authoring する必要があり、`.idl` と投影生成が Katachi.Core に持ち込まれる。
- それは「XAML 非依存の素の静的ライブラリ」という Core の位置づけを壊し、テストのビルド構成も複雑にする。
- よって `IAsyncAction` を返し、進捗は `std::function<void(BatchProgress const&)>` で通知する。UI スレッドへのマーシャリングは App 側の責務とする。

## D-010 ビルドは Visual Studio 2026 (v18) / MSVC v145 で行う(CLAUDE.md §1 の改訂)

- 開発機に VS2022 は導入されておらず、VS2026 Community のみが存在する。
- v145 ツールセットと Windows SDK 10.0.26100.0 で C++20 / C++/WinRT の要件は満たされる。
- 単独開発であり、他環境とのツールチェーン一致を優先する理由がない。

## D-011 Catch2 は amalgamated ソースを同梱する(CLAUDE.md §5 / §8 の改訂)

- Catch2 に NuGet パッケージは存在しない(nuget.org の `packageid:Catch2` が 0 件)。v3 でコンパイル必須になった際に配布が取り下げられたため。
- vcpkg も開発機に導入されておらず、clone と `VCPKG_ROOT` 設定を初回手順に足すことになる。公式リリースの amalgamated 2 ファイルを置けばその手間が消える。
- ライセンスは BSL-1.0 で MIT と両立し、テスト専用なので配布物には含まれない。入手元と SHA-256 は `THIRD-PARTY-NOTICES.md` に記録した。

## D-012 Katachi.Core / Katachi.Tests は NuGet パッケージを使わない

- Windows SDK 10.0.26100.0 が C++/WinRT の投影ヘッダ(`cppwinrt\winrt\windows.graphics.imaging.h` 等)を同梱している。
- したがって Core と Tests は `windowsapp.lib` へのリンクだけで済み、`Microsoft.Windows.CppWinRT` パッケージが要らない。
- Windows App SDK が必要になるのは Phase 5 の `Katachi.App` からで、パッケージ依存はその 1 プロジェクトに閉じ込める。

## D-013 全プロジェクトで /utf-8 を指定する

- 開発機のシステムロケールが日本語(CP932)のため、UTF-8 の日本語コメントが MSVC に文字化けして解釈され C2001 でビルドが落ちた。
- ソースに BOM を付ける方法もあるが、`/utf-8`(ソース・実行文字セットの双方を UTF-8 に固定)の方が環境非依存で確実。
- 新規プロジェクトを追加する際も必ず同じ指定を入れること。

## D-014 Rename の連番は末尾の (n) を解釈して次の番号に進める

- "photo (2).png" が衝突したとき "photo (2) (2).jpg" ではなく "photo (3).jpg" とする。繰り返しても名前が伸びない。
- 連番と認めるのは「空白 + ( + 先頭ゼロなしの 1 以上の十進数 + )」が末尾にあり、かつその手前に base が残る形だけ。それ以外は名前の一部として扱う。
- base が空になる "(2)" のような名前は連番とみなさない。解釈すると先頭が空白のファイル名を作ってしまうため。

## D-015 リサイズ指定が元画像より大きい場合は指定どおり拡大する

- CLAUDE.md §4 に拡大に関する記述がなく、抑制するかどうかの判断が必要だった。
- 「縮小のみ」にすると「指定したのに寸法が変わらない」という説明を UI 側に持つ必要が生じる。
- AllowUpscale のようなフラグも足さない。§2 のスコープを広げず、ユーザーの指定をそのまま尊重する。

## D-016 出力時の既定拡張子を 1 つに固定する

- 同一フォーマットに複数の拡張子があるため(`.jpg/.jpeg/.jpe/.jfif` 等)、出力側は 1 つに決めないと命名が揺れる。
- JPEG は `.jpg`、TIFF は `.tiff`、JPEG XR は `.jxr`、HEIF は `.heic` とする。入力側は別名も全て受け付ける。
- `FormatFromExtension(DefaultExtension(f)) == f` をテストで固定し、往復が壊れないようにした。

## D-017 リサイズ寸法は境界で int32_t として受ける

- CLAUDE.md §5-4 が「0 や負値の拒否」をテストで固定せよと指示しているが、uint32_t では負値が表現できずテストが書けない。
- そこで ResizeSpec は std::optional<int32_t> で受け、Validate が 0 以下を InvalidResizeDimension として弾く。
- 検証を通った後に uint32_t の PixelSize へ落とす。符号付きが漏れるのは境界の値型だけに留める。

## D-018 ImageConverter の公開 API は同期関数にする

- `IAsyncOperation<T>` は T が WinRT 型でないと成立せず、`ConversionResult` を authoring すると D-009 で避けた `.idl` と投影生成が Katachi.Core に戻ってくる。
- よって公開 API は `ConversionResult Convert(...)` とし、内部の WinRT 非同期(`OpenAsync` / `CreateAsync` / `FlushAsync`)は `.get()` で待つ。
- 呼び出しは常にバックグラウンドスレッドから行う前提とする(テストの main は MTA、App 側は `resume_background` 済み)。UI スレッドから直接呼んではならない。

## D-019 アルファ合成の要否はフォーマットごとの表で固定する

- CLAUDE.md §4.2 は「アルファを持つ入力を JPEG 等に出力する場合」としか書いておらず、「等」の範囲を決める必要があった。
- `SupportsAlpha` を Png / Tiff / JpegXr / Heif = true、Jpeg / Bmp / Gif = false とし、false のフォーマットへの出力時のみ `AlphaBackground` で合成する。
- BMP と GIF は理屈上は透過を持てるが、SoftwareBitmap を経由すると実質失われる。中途半端な結果を出すより合成側に倒す。

## D-020 出力は一時ファイルに書いてから移動する

- `FlushAsync` の途中で失敗すると 0 バイトや不完全な出力ファイルが残り、CLAUDE.md §7 の受け入れ基準に反する。
- 出力先と同じフォルダに一意な一時名で書き、成功したときだけ最終名へ移動する(`MoveAndReplaceAsync`)。同一ボリュームなので移動は原子的に近い。
- `Overwrite` 指定でも、変換が成功するまで既存ファイルを壊さないという性質が副次的に得られる。

## D-021 拡張子を偽装したファイルは内容に従って変換する

- 中身が PNG で名前が `.jpg` のようなファイルは実際に流通しており、入力として拒む理由がない。
- `BitmapDecoder::CreateAsync` はストリームの内容でデコーダを選ぶため、拡張子と食い違っても正しく読める。この挙動をそのまま仕様とする。
- 警告や確認は出さない。CLAUDE.md §7 の受け入れ基準は「クラッシュしないこと」であり、変換成功はそれを満たす。

## D-022 CreateForTranscodingAsync は v1.0 では使わない

- CLAUDE.md §4.2 が「メタデータ保持が必要かつ同一フォーマット系なら」と条件付きで挙げているが、必須要件ではない。
- 効くのは同一フォーマットへ無加工で書き出す場合だけで、変換ツールとしての主用途から外れる。
- パイプラインが二系統に分かれるとテストの組み合わせが倍になる。必要になった時点で v1.1 以降に検討する。

## D-023 ConversionErrorKind に InvalidOptions を足す

- CLAUDE.md §4.6 の 8 種は HRESULT 由来の失敗しか想定しておらず、`Validate` が返す品質やリサイズ寸法の不正に当てはまるものが無かった。
- `Unknown` に落とすと、原因が特定できている失敗までユーザーには「不明なエラー」と見える。UI が事前に防ぐ想定でも、Core が理由を落とす理由にはならない。
- `UnsupportedTargetFormat` だけは既存の `UnsupportedFormat` に寄せる。ユーザーにとっては「そのフォーマットには出力できない」であり、指定ミスとは意味が違う。

## D-024 バッチの結果は進捗コールバックで 1 件ずつ返す

- D-009 で戻り値を `IAsyncAction` に固定したため、`std::vector<ConversionResult>` を返す口が無い。`IAsyncOperation<T>` は D-018 と同じ理由で採れない。
- そこで `BatchProgress` に「直近に完了した 1 件の `ConversionResult`」を載せ、完了ごとに 1 回だけ通知する。呼び出し側が積めば全件の一覧になる。
- 公開 API は既存の `Convert` に合わせて自由関数 `ConvertBatchAsync` とする。出力先フォルダはバッチ単位の関心事なので `ConversionOptions` には入れず引数で受ける。

## D-025 キャンセルされたバッチは未処理ファイルの結果を作らない

- 中断はファイルの境界でだけ行う(CLAUDE.md §4.3)。着手していないファイルを「失敗」とも「スキップ」とも記録するのは実態に合わない。
- よって残りのファイルには通知を出さず、`IAsyncAction` を Canceled のまま終える。`get()` / `co_await` は `winrt::hresult_canceled` を投げる。
- App 側は入力ファイルの一覧を持っているため、通知が来なかった行を「未処理」として表示できる。`ConversionErrorKind::Cancelled` は HRESULT 由来の中断を分類するために残す。

## D-026 XAML マークアップコンパイラは WinUI 側の定義で上書きして呼ぶ

- VS の C++ ビルドで XAML を処理する導線 (`BeforeClCompileTargets` への `MarkupCompilePass1` 追加など) は、AppContainer 用の props からしか有効にならない。デスクトップ構成では `_CppCommonExtensionTargets` を自分で指す必要がある。
- そこで指す VC 付属の `WindowsXaml\v18.0\8.2` は UWP 時代のもので、`MarkupCompilePass1/2` に `Language="$(Language)"` (= `C++`) を渡す。結果として C++/CX のコードが生成され、CLAUDE.md §1 の「C++/CX 使用禁止」に反するどころかビルドが通らない。
- WinUI パッケージ側の同名ターゲットは `Language="$(XamlLanguage)"` (= `CppWinRT`) を渡すので、`Microsoft.Cpp.targets` の後で同内容の `build\` 側を読み直して定義を上書きする。同じパスの再インポートは MSBuild に無視されるため、`buildTransitive\` ではなく `build\` を指すこと。

## D-027 Katachi.Core / Katachi.Tests も Microsoft.Windows.CppWinRT を参照する(D-012 の改訂)

- Windows SDK 10.0.26100 が同梱する C++/WinRT は 2.0.250303.5、Katachi.App が WinUI のために必要とする NuGet 版は 2.0.250303.1 で、版が食い違う。
- C++/WinRT は `#pragma detect_mismatch("C++/WinRT version", ...)` を埋め込むため、版の違う `Katachi.Core.lib` を App にリンクすると LNK2038 で必ず落ちる。抑止するマクロは無い。
- よって 3 プロジェクトすべてで同じパッケージ版を使う。`/restore` は §8 のビルド手順に元から入っており、clone 直後にビルドできる性質は保たれる。

## D-028 非パッケージの設定は ApplicationData::GetForUnpackaged を使う(D-008 の改訂)

- D-008 は `GetDefault()` を指定していたが、非パッケージ構成(D-003)では `ERROR_STATE_LOAD_STORE_FAILED` (0x80073D54) で落ちる。パッケージ ID が無いと保存先を決められないため。
- Windows App SDK は同じ用途に `GetForUnpackaged(publisher, product)` を用意している。`%LOCALAPPDATA%\<publisher>\<product>\` に保存され、LocalSettings の API はまったく同じ。
- publisher は `SilentMalachite`、product は `Katachi` を使う。両方 `Settings.cpp` の定数に閉じ込める。

## D-029 XAML にバインドするコレクションは IInspectable で持つ

- `IVector<String>` を `ComboBox.ItemsSource` に x:Bind すると、表示の直前に stowed exception (0x80070002) でプロセスが落ちた。`IVector<Katachi.App.FileEntry>` のような WinRT 型のコレクションでは起きない。
- C++/WinRT の `single_threaded_vector<hstring>` は XAML 側が要求する型付き列挙に噛み合わない。値型の要素を持つコレクションを XAML に渡してはならない。
- よって UI に見せるコレクションは `IVector<IInspectable>` とし、要素は `box_value` して入れる。UI に出さない `InputExtensions` は `IVector<String>` のままでよい。

## D-030 .idl は UTF-8 BOM 付きで保存する

- BOM の無い UTF-8 の .idl に日本語コメントを書くと、midlrt がその直後の宣言を 1 行まるごと読み飛ばす。CP932 として解釈され、コメント末尾のバイトが改行を食うため。
- 症状はビルドエラーではなく「宣言したはずのメンバーが投影に現れない」という形で出る。原因にたどり着くまでが長い。
- C++ ソースは `/utf-8` (D-013) で解決済みだが、midlrt には同等の指定が無い。.idl は BOM を付けて保存すること。

## D-031 行カバレッジは Microsoft.CodeCoverage.Console で測る

- 開発機に OpenCppCoverage は無く、Visual Studio 2026 Community に同梱の `Microsoft.CodeCoverage.Console.exe` だけで native の行カバレッジが取れる。追加の導入物を増やさない方針(D-011 / D-012)に合う。
- 手順は `collect -f coverage` で `.coverage` を取り、`merge -f cobertura` で XML に変換して集計する。`collect -f cobertura` は直接指定すると失敗するため 2 段階にする。
- `BatchConverter.cpp` は集計に現れない。`ConvertBatchAsync` がコルーチンで、`ConvertOne` / `PathExists` ともども `instrumentation_failure` として計装から外されるため。リンカに `/PROFILE` を足しても変わらなかったので、ツール側の制約として受け入れる。

## D-032 連番の命名規則は「元の名前 + _NNN」とし、衝突時は既存の方針に委ねる

- CLAUDE.md §2 は「命名規則(元名維持 / 連番)」としか書いておらず、書式を決める必要があった。元の名前を捨てるとどの入力がどの出力になったか追えなくなるため、元の名前を残して後ろに 3 桁ゼロ埋めの通し番号を付ける (`photo_001.jpg`)。番号は入力の並び順に 1 から振り、999 を超えたら桁が伸びる。
- UI で指定できるのは元の名前の前に付くプレフィックスだけとし、開始番号と桁数は固定する。指定を増やすほど検証と説明が増えるわりに、単独開発のツールで得るものが少ない。プレフィックスにファイル名として使えない文字が入った場合は `OptionsError::InvalidNamePrefix` で弾き、変換を始める前に UI が止める。
- 連番で作った名前が出力先に既にあるときは、`CollisionPolicy` をそのまま適用する(Rename なら `photo_001 (2).jpg`)。空いている番号まで進める案は「n 件目 = 番号 n」が崩れ、衝突の扱いが二系統になるため採らない。

## D-033 画面が低いときは変換設定をスクロールさせる

- D-032 で命名規則の行を足したことで内容の高さが約 990px になり、720p の画面では実行ボタンの行が窓の外に出た。ウィンドウは画面より高くできないため、既定サイズを大きくするだけでは解決しない。
- 一覧 (Row 1) と設定 (Row 2) をどちらも星サイズにして残りを等分し、設定側を `ScrollViewer` に入れる。実行ボタンと結果表示 (Row 3 / Row 4) は Auto のままなので、どれだけ低い画面でも押し出されない。
- 設定の行には `MaxHeight="440"` を置く。設定は縦に伸ばしても余白が増えるだけで、高い画面では一覧に高さを回した方が役に立つため。既定のウィンドウ高さは 940 から 1010 に上げた。

## D-034 アイコンとバージョン情報は .rc で埋め込む

- 非パッケージ配布 (D-003) では appxmanifest が無く、exe 自身にアイコンとバージョン情報を持たせるしかない。`Katachi.App.rc` を 1 つ足し、ID 1 の `ICON` と `VS_VERSION_INFO` を置く。
- `.ico` は 16/24/32/48/64/128/256px を収め、256px だけ PNG 圧縮、それ以外は DIB とする。`System.Drawing.Icon` を含む古い経路は PNG エントリを読めないため。
- `.rc` は UTF-8 BOM 付きで保存する。rc.exe にはソースの文字コードを指定する手段が無く、BOM が無いと日本語コメントが CP932 として解釈される (D-030 と同じ)。

## D-035 高さは変換設定に先に配る (D-033 の改訂)

- D-033 は一覧と設定で残りを等分したが、その配分では 1080p / 拡大 150% の実機で設定側が常にスクロールし、同名ファイルと出力ファイル名の行が最初から見えなかった。使う頻度が高いのは設定側で、空の一覧に高さを割く意味は薄い。
- 設定の行を `Auto` にして先に必要な高さを取らせ、一覧の行 (`*`, MinHeight 120) が残りを取る形に変える。`ScrollViewer` の `MaxHeight="440"` は据え置き、これを超える場合 (文字を大きくした場合など) だけ設定側がスクロールする。
- 実行ボタンと結果表示の行が Auto のままで押し出されない点は D-033 と変わらない。1024x768 以上の画面なら全体が入る。
