# 行カバレッジの測り方と結果

CLAUDE.md §7 の「`Katachi.Core` のカバレッジが行ベースで 80% 以上」を確認するための手順と、
最後に測った結果を残す。測り方の背景は `docs/decisions.md` の D-031 を参照。

## 手順

Visual Studio 2026 Community に同梱の `Microsoft.CodeCoverage.Console.exe` を使う。
追加の導入物は要らない。`collect -f cobertura` は直接指定すると失敗するため 2 段階にする。

```powershell
$cc = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\Extensions\Microsoft\CodeCoverage.Console\Microsoft.CodeCoverage.Console.exe"

& $cc collect -f coverage -o katachi.coverage .\x64\Debug\Katachi.Tests.exe
& $cc merge katachi.coverage -f cobertura -o katachi.cobertura.xml
```

集計は cobertura XML の `line` 要素を数える。Windows SDK のヘッダやテスト自身も
XML に含まれるため、`Katachi.Core` のファイル名で絞ってから合計する。

```powershell
[xml]$x = Get-Content katachi.cobertura.xml
$names = @("ImageConverter.cpp","ConversionResult.cpp","FormatProbe.cpp",
           "OutputNamer.cpp","ImageFormat.cpp","ConversionOptions.cpp","ConversionOptions.h")
$lines = $x.coverage.packages.package.classes.class |
    Where-Object { $names -contains (Split-Path $_.filename -Leaf) } |
    ForEach-Object { $_.lines.line }
$total = @($lines).Count
$hit = @($lines | Where-Object { [int]$_.hits -gt 0 }).Count
"{0} / {1} = {2}%" -f $hit, $total, [math]::Round(100.0 * $hit / $total, 2)
```

## 結果 (2026-08-20 / テスト 119 ケース・501 アサーション)

| ファイル | 行数 | 実行された行 |
|---|---:|---:|
| ConversionOptions.cpp | 41 | 41 |
| ConversionOptions.h | 6 | 6 |
| ConversionResult.cpp | 33 | 33 |
| FormatProbe.cpp | 46 | 46 |
| ImageConverter.cpp | 109 | 106 |
| ImageFormat.cpp | 76 | 76 |
| OutputNamer.cpp | 72 | 72 |
| **合計** | **383** | **380 (99.22%)** |

### 未実行の 3 行

いずれも到達させる価値より、そのために足す仕掛けの方が高くつくと判断して残している。

- `ImageConverter.cpp:58` — `KindFor` の `default:` に落ちたときの `Unknown`。
  `OptionsError` の全ての値を上の `case` が拾うため、現状は到達しない。列挙に値が
  増えたときの受け皿として残す。
- `ImageConverter.cpp:213,215` — 一時ファイルの後始末 (`DiscardTempFile`) で
  `DeleteAsync` が失敗したときの `catch`。失敗を再現するには変換中に外部から
  ファイルをロックする必要がある。

## 測れない箇所

`BatchConverter.cpp` は cobertura XML に現れない。`ConvertBatchAsync` がコルーチンで、
`ConvertOne` / `PathExists` ともども `instrumentation_failure` として計装から外れるため
(D-031)。振る舞いは `Katachi.Tests/BatchConverterTests.cpp` の 10 ケースで押さえている。

このファイル(空行とコメントを除いて 55 行)を仮に 1 行も実行されなかったものとして
足しても 380 / 438 = 86.8% となり、§7 の 80% は下回らない。
