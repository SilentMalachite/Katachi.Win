#pragma once

// 変換 1 件の結果 (CLAUDE.md §4.6)。Core は例外を投げず、失敗もこの型で返す。
// Katachi.Tests は Core の pch を使わないため、このヘッダは単体で完結させる。

#include "OutputNamer.h"

#include <winrt/base.h>

#include <string>
#include <string_view>

namespace Katachi::Core
{
    enum class ConversionStatus
    {
        Succeeded,
        Skipped,
        Failed,
    };

    // UI 側で .resw の文字列にマップする。C++ 内にメッセージを書かない。
    enum class ConversionErrorKind
    {
        None,
        FileNotFound,
        AccessDenied,
        UnsupportedFormat,
        InvalidOptions,
        CorruptedInput,
        OutOfMemory,
        DiskFull,
        Cancelled,
        Unknown,
    };

    struct ConversionResult
    {
        ConversionStatus Status{ ConversionStatus::Failed };
        ConversionErrorKind Error{ ConversionErrorKind::None };
        OutputSkipReason SkipReason{ OutputSkipReason::None };
        std::wstring InputPath;
        std::wstring OutputPath;

        // ログ専用。HRESULT の生値をユーザーに見せてはならない (§4.6)。
        winrt::hresult RawHresult{};
    };

    // HRESULT を UI に見せられる種別へ畳む。成功値は None、表に無い値は Unknown。
    ConversionErrorKind ClassifyHresult(winrt::hresult hr) noexcept;

    ConversionResult MakeSuccess(std::wstring_view inputPath, std::wstring_view outputPath);

    ConversionResult MakeSkipped(std::wstring_view inputPath,
                                 std::wstring_view outputPath,
                                 OutputSkipReason reason);

    ConversionResult MakeFailure(std::wstring_view inputPath,
                                 std::wstring_view outputPath,
                                 winrt::hresult hr);
}
