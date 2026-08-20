#pragma once

// 出力ファイル名の決定と衝突回避 (CLAUDE.md §4.4)。
// 実ファイルへの問い合わせは PathExistsFn として注入するため、
// この関数はファイルシステムに触れない。

#include "ConversionOptions.h"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace Katachi::Core
{
    enum class OutputDecision
    {
        Write,      // 新規に書き込む
        Overwrite,  // 既存ファイルを上書きする
        Skip,       // 書き込まない
    };

    enum class OutputSkipReason
    {
        None,
        SameAsInput,          // 入力と出力が同一パスに解決された
        CollisionPolicySkip,  // 衝突したが方針が Skip だった
    };

    struct OutputPlan
    {
        OutputDecision Decision{ OutputDecision::Write };
        std::wstring Path;
        OutputSkipReason Reason{ OutputSkipReason::None };
    };

    // 出力先候補が既に存在するかを返す。テストからは偽の実装を渡す。
    using PathExistsFn = std::function<bool(std::wstring_view)>;

    // 出力パスを決める。
    // targetFormat は Validate 済み(エンコーダを持つ)であることを前提とする。
    //
    // naming が Sequential のとき sequenceNumber を名前に焼き込む。バッチの
    // 何件目かは Core の外(呼び出し側のループ)にしか無いため引数で受ける。
    // 番号は 1 始まり (docs/decisions.md D-032)。
    OutputPlan PlanOutput(std::wstring_view inputPath,
                          std::wstring_view outputFolder,
                          ImageFormat targetFormat,
                          CollisionPolicy policy,
                          PathExistsFn const& exists,
                          NamingSpec const& naming = {},
                          uint32_t sequenceNumber = 1);
}
