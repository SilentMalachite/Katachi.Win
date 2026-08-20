#pragma once

// 複数ファイルの逐次変換・進捗・キャンセル (CLAUDE.md §4.3)。
// Katachi.Tests は Core の pch を使わないため、このヘッダは単体で完結させる。

#include "ConversionOptions.h"
#include "ConversionResult.h"

#include <winrt/Windows.Foundation.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Katachi::Core
{
    // 1 件が完了するたびに 1 回だけ通知する。
    struct BatchProgress
    {
        uint32_t Completed{};  // この通知を含む完了件数。1 から Total まで単調増加する。
        uint32_t Total{};
        ConversionResult Result;  // 直近に完了した 1 件 (成功 / スキップ / 失敗)。
    };

    // バックグラウンドスレッドから呼ばれる。UI スレッドへのマーシャリングは
    // App 側の責務 (docs/decisions.md D-009)。空でもよい。
    using BatchProgressCallback = std::function<void(BatchProgress const&)>;

    // inputPaths を宣言順に 1 件ずつ変換し、outputFolder へ書き出す。
    // 出力パスの決定と衝突回避は OutputNamer に従う。
    //
    // 1 件の失敗はバッチを止めない。結果は progress で 1 件ずつ返す
    // (IAsyncAction は値を返せないため。docs/decisions.md D-024)。
    //
    // キャンセルは各ファイルの開始前にだけ効き、書き込みの途中では中断しない。
    // キャンセルされると返した IAsyncAction は Canceled になり、
    // get() / co_await は winrt::hresult_canceled を投げる (D-025)。
    winrt::Windows::Foundation::IAsyncAction ConvertBatchAsync(
        std::vector<std::wstring> inputPaths,
        std::wstring outputFolder,
        ConversionOptions options,
        BatchProgressCallback progress);
}
