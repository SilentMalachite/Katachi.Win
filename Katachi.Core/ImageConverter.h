#pragma once

// 単一ファイルの変換 (CLAUDE.md §4.2)。
// Katachi.Tests は Core の pch を使わないため、このヘッダは単体で完結させる。

#include "ConversionOptions.h"
#include "ConversionResult.h"

#include <string_view>

namespace Katachi::Core
{
    // inputPath を options に従って outputPath へ変換する。
    //
    // outputPath は決定済みのパスであること。衝突回避と入出力同一の検出は
    // OutputNamer の責務で、ここでは行わない。overwrite は既存ファイルを
    // 置き換えてよいかどうか (OutputDecision::Overwrite に対応する)。
    //
    // 例外は投げず、失敗は ConversionResult で返す (§4.6)。
    // 内部で WinRT の非同期 API を待つため、必ずバックグラウンドスレッドから
    // 呼ぶこと。UI スレッドから呼ぶとデッドロックする (docs/decisions.md D-018)。
    ConversionResult Convert(std::wstring_view inputPath,
                             std::wstring_view outputPath,
                             bool overwrite,
                             ConversionOptions const& options);
}
