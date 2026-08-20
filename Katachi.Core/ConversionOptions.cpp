#include "pch.h"

#include "ConversionOptions.h"

#include <algorithm>
#include <string_view>

namespace Katachi::Core
{
    namespace
    {
        bool IsValidDimension(std::optional<int32_t> const& value) noexcept
        {
            return !value.has_value() || value.value() > 0;
        }

        // Windows のファイル名に使えない文字。制御文字もまとめて弾く。
        constexpr std::wstring_view kInvalidNameChars = LR"(\/:*?"<>|)";

        bool IsUsableInFileName(std::wstring const& prefix) noexcept
        {
            return std::none_of(prefix.begin(), prefix.end(), [](wchar_t const c) {
                return c < L' ' || kInvalidNameChars.find(c) != std::wstring_view::npos;
            });
        }

        // numerator * scaleNumerator / scaleDenominator を四捨五入し、
        // 1px を下回らせない。64bit で計算して桁溢れを避ける。
        uint32_t ScaleRounded(uint32_t value, uint32_t scaleNumerator, uint32_t scaleDenominator) noexcept
        {
            int64_t const product = static_cast<int64_t>(value) * scaleNumerator;
            int64_t const denominator = static_cast<int64_t>(scaleDenominator);
            int64_t const rounded = (product + denominator / 2) / denominator;

            return static_cast<uint32_t>(std::max<int64_t>(rounded, 1));
        }
    }

    OptionsError Validate(ConversionOptions const& options) noexcept
    {
        if (!EncoderIdFor(options.TargetFormat).has_value())
        {
            return OptionsError::UnsupportedTargetFormat;
        }

        // NaN も弾くため否定形で書く
        if (!(options.JpegQuality >= 0.0f && options.JpegQuality <= 1.0f))
        {
            return OptionsError::InvalidQuality;
        }

        if (!IsValidDimension(options.Resize.Width) || !IsValidDimension(options.Resize.Height))
        {
            return OptionsError::InvalidResizeDimension;
        }

        // 元の名前を維持するときは使わない値なので、不正でも見ない。
        if (options.Naming.Rule == NamingRule::Sequential && !IsUsableInFileName(options.Naming.Prefix))
        {
            return OptionsError::InvalidNamePrefix;
        }

        return OptionsError::None;
    }

    std::optional<PixelSize> ComputeTargetSize(PixelSize source, ResizeSpec const& spec) noexcept
    {
        if (!spec.Width.has_value() && !spec.Height.has_value())
        {
            return std::nullopt;
        }

        if (!IsValidDimension(spec.Width) || !IsValidDimension(spec.Height))
        {
            return std::nullopt;
        }

        if (source.Width == 0 || source.Height == 0)
        {
            return std::nullopt;
        }

        auto const requestedWidth = spec.Width.has_value()
            ? std::optional<uint32_t>{ static_cast<uint32_t>(spec.Width.value()) }
            : std::nullopt;
        auto const requestedHeight = spec.Height.has_value()
            ? std::optional<uint32_t>{ static_cast<uint32_t>(spec.Height.value()) }
            : std::nullopt;

        if (!spec.MaintainAspectRatio)
        {
            // 指定がない側は元の寸法を保つ
            return PixelSize{
                requestedWidth.value_or(source.Width),
                requestedHeight.value_or(source.Height),
            };
        }

        if (requestedWidth.has_value() && requestedHeight.has_value())
        {
            // 枠に内接させる。幅基準と高さ基準のうち小さい方を採る。
            bool const widthIsBinding =
                static_cast<int64_t>(requestedWidth.value()) * source.Height <=
                static_cast<int64_t>(requestedHeight.value()) * source.Width;

            return widthIsBinding
                ? PixelSize{ requestedWidth.value(),
                             ScaleRounded(source.Height, requestedWidth.value(), source.Width) }
                : PixelSize{ ScaleRounded(source.Width, requestedHeight.value(), source.Height),
                             requestedHeight.value() };
        }

        if (requestedWidth.has_value())
        {
            return PixelSize{ requestedWidth.value(),
                              ScaleRounded(source.Height, requestedWidth.value(), source.Width) };
        }

        return PixelSize{ ScaleRounded(source.Width, requestedHeight.value(), source.Height),
                          requestedHeight.value() };
    }
}
