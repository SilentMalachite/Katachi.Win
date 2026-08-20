#pragma once

// 変換パラメータの値型。Katachi.Tests は Core の pch を使わないため
// このヘッダは単体で完結させる (CLAUDE.md §3)。

#include "ImageFormat.h"

#include <cstdint>
#include <optional>

namespace Katachi::Core
{
    struct PixelSize
    {
        uint32_t Width{};
        uint32_t Height{};

        friend bool operator==(PixelSize const&, PixelSize const&) = default;
    };

    // 寸法は符号付きで受ける。UI から渡る 0 や負値を Validate で
    // 弾けるようにするため (docs/decisions.md D-017)。
    struct ResizeSpec
    {
        std::optional<int32_t> Width;
        std::optional<int32_t> Height;
        bool MaintainAspectRatio = true;
    };

    // 出力先に同名ファイルがあったときの方針 (CLAUDE.md §4.4)。
    enum class CollisionPolicy
    {
        Overwrite,
        Rename,
        Skip,
    };

    struct ConversionOptions
    {
        ImageFormat TargetFormat = ImageFormat::Unknown;

        // JPEG / HEIF の ImageQuality (0.0-1.0)。他フォーマットでは無視される。
        float JpegQuality = 0.9f;

        ResizeSpec Resize;

        // アルファを持つ入力を不透明フォーマットへ出力するときの背景色 (§4.2)。
        // 0xAARRGGBB。既定は不透明の白。
        uint32_t AlphaBackground = 0xFFFFFFFFu;

        CollisionPolicy Collision = CollisionPolicy::Rename;
    };

    enum class OptionsError
    {
        None,
        UnsupportedTargetFormat,
        InvalidQuality,
        InvalidResizeDimension,
    };

    // 検証は「出力フォーマット → 品質 → リサイズ寸法」の順に行い、
    // 最初に見つかった問題を返す。
    OptionsError Validate(ConversionOptions const& options) noexcept;

    // リサイズ後の寸法を求める。リサイズ不要なら nullopt。
    // 指定が不正な場合と元の寸法が 0 の場合も nullopt を返す。
    std::optional<PixelSize> ComputeTargetSize(PixelSize source, ResizeSpec const& spec) noexcept;
}
