#pragma once

// Katachi.Core は XAML に依存しない (CLAUDE.md §3)。
// Katachi.Tests は Core の pch を使わないため、このヘッダは単体で完結させる。

#include <winrt/base.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Katachi::Core
{
    // CLAUDE.md §4.1 の対応フォーマット表に対応する。
    // 実行環境で実際に使えるかどうかは FormatProbe が判定する。
    enum class ImageFormat
    {
        Unknown,
        Png,
        Jpeg,
        Bmp,
        Gif,
        Tiff,
        JpegXr,
        Heif,
        WebP,
        Avif,
    };

    // 拡張子からフォーマットを判定する。
    // 先頭のドットは省略可、大文字小文字は無視する。該当なしは Unknown。
    ImageFormat FormatFromExtension(std::wstring_view extension);

    // アルファチャンネルを保持したまま出力できるフォーマットか
    // (docs/decisions.md D-019)。false のものへ出力するときは背景色と合成する。
    bool SupportsAlpha(ImageFormat format) noexcept;

    // 出力時に使う既定の拡張子。先頭にドットを含む。Unknown は空を返す。
    std::wstring_view DefaultExtension(ImageFormat format) noexcept;

    // 入力として受け付ける拡張子。先頭にドットを含み、小文字で返す。
    // 出力側は DefaultExtension の 1 つに固定する (docs/decisions.md D-016)。
    std::vector<std::wstring> KnownExtensions(ImageFormat format);

    // エンコーダの GUID。WIC にエンコーダが存在しない WebP / AVIF は nullopt。
    std::optional<winrt::guid> EncoderIdFor(ImageFormat format);

    // デコーダの GUID。専用 ID を持たない AVIF は nullopt。
    std::optional<winrt::guid> DecoderIdFor(ImageFormat format);

    // EncoderIdFor の逆変換。該当なしは Unknown。
    ImageFormat FormatFromEncoderId(winrt::guid const& encoderId) noexcept;
}
