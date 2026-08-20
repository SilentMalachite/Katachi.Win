#pragma once

// 実行環境で実際に使えるコーデックの判定 (CLAUDE.md §4.1)。
// ハードコードした対応表を持たず、起動時に WIC へ問い合わせる。
// Katachi.Tests は Core の pch を使わないため、このヘッダは単体で完結させる。

#include "ImageFormat.h"

#include <vector>

namespace Katachi::Core
{
    struct CodecSupport
    {
        ImageFormat Format{ ImageFormat::Unknown };
        bool CanDecode{};
        bool CanEncode{};

        friend bool operator==(CodecSupport const&, CodecSupport const&) = default;
    };

    // 既知フォーマットを ImageFormat の宣言順に並べた表。
    // 未対応のフォーマットも CanDecode/CanEncode を false にして残す。
    using CodecSupportTable = std::vector<CodecSupport>;

    // 実機の WIC に問い合わせる唯一の関数。列挙に時間がかかるため、
    // 呼び出し側で 1 度だけ実行して結果を保持すること。
    CodecSupportTable ProbeInstalledCodecs();

    // 表に無いフォーマットは「どちらも不可」として返す。
    CodecSupport SupportFor(CodecSupportTable const& table, ImageFormat format) noexcept;

    // UI にバインドする候補。表の並び順を保つ。
    std::vector<ImageFormat> InputCandidates(CodecSupportTable const& table);
    std::vector<ImageFormat> OutputCandidates(CodecSupportTable const& table);
}
