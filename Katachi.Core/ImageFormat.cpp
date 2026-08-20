#include "pch.h"

#include "ImageFormat.h"

#include <algorithm>
#include <array>

namespace Katachi::Core
{
    namespace
    {
        namespace Imaging = winrt::Windows::Graphics::Imaging;

        struct ExtensionEntry
        {
            std::wstring_view Extension;  // ドットを含まない小文字
            ImageFormat Format;
        };

        constexpr ExtensionEntry kExtensions[]{
            { L"png",  ImageFormat::Png },
            { L"jpg",  ImageFormat::Jpeg },
            { L"jpeg", ImageFormat::Jpeg },
            { L"jpe",  ImageFormat::Jpeg },
            { L"jfif", ImageFormat::Jpeg },
            { L"bmp",  ImageFormat::Bmp },
            { L"gif",  ImageFormat::Gif },
            { L"tif",  ImageFormat::Tiff },
            { L"tiff", ImageFormat::Tiff },
            { L"jxr",  ImageFormat::JpegXr },
            { L"wdp",  ImageFormat::JpegXr },
            { L"hdp",  ImageFormat::JpegXr },
            { L"heic", ImageFormat::Heif },
            { L"heif", ImageFormat::Heif },
            { L"webp", ImageFormat::WebP },
            { L"avif", ImageFormat::Avif },
        };

        // エンコーダを持つフォーマット。FormatFromEncoderId の探索対象。
        constexpr ImageFormat kEncodableFormats[]{
            ImageFormat::Png,  ImageFormat::Jpeg, ImageFormat::Bmp,
            ImageFormat::Gif,  ImageFormat::Tiff, ImageFormat::JpegXr,
            ImageFormat::Heif,
        };

        // 拡張子に非 ASCII は現れない前提で ASCII 範囲のみ畳む。
        // ロケール依存の towlower を避けるため自前で持つ。
        constexpr wchar_t ToLowerAscii(wchar_t c) noexcept
        {
            return (c >= L'A' && c <= L'Z')
                ? static_cast<wchar_t>(c - L'A' + L'a')
                : c;
        }

        constexpr bool EqualsIgnoreCaseAscii(std::wstring_view left, std::wstring_view right) noexcept
        {
            return left.size() == right.size()
                && std::equal(left.begin(), left.end(), right.begin(),
                    [](wchar_t a, wchar_t b) { return ToLowerAscii(a) == ToLowerAscii(b); });
        }
    }

    std::vector<std::wstring> KnownExtensions(ImageFormat const format)
    {
        std::vector<std::wstring> extensions;
        if (format == ImageFormat::Unknown)
        {
            return extensions;
        }

        for (ExtensionEntry const& entry : kExtensions)
        {
            if (entry.Format == format)
            {
                extensions.emplace_back(L"." + std::wstring{ entry.Extension });
            }
        }

        return extensions;
    }

    ImageFormat FormatFromExtension(std::wstring_view extension)
    {
        if (!extension.empty() && extension.front() == L'.')
        {
            extension.remove_prefix(1);
        }

        if (extension.empty())
        {
            return ImageFormat::Unknown;
        }

        for (ExtensionEntry const& entry : kExtensions)
        {
            if (EqualsIgnoreCaseAscii(extension, entry.Extension))
            {
                return entry.Format;
            }
        }

        return ImageFormat::Unknown;
    }

    bool SupportsAlpha(ImageFormat const format) noexcept
    {
        switch (format)
        {
        case ImageFormat::Png:
        case ImageFormat::Tiff:
        case ImageFormat::JpegXr:
        case ImageFormat::Heif:
            return true;

        // BMP と GIF は理屈上は透過を持てるが、SoftwareBitmap を経由すると
        // 実質失われる。中途半端な結果を出さず合成側に倒す (D-019)。
        case ImageFormat::Jpeg:
        case ImageFormat::Bmp:
        case ImageFormat::Gif:
        case ImageFormat::WebP:
        case ImageFormat::Avif:
        case ImageFormat::Unknown:
        default:
            return false;
        }
    }

    std::wstring_view DefaultExtension(ImageFormat format) noexcept
    {
        switch (format)
        {
        case ImageFormat::Png:    return L".png";
        case ImageFormat::Jpeg:   return L".jpg";  // docs/decisions.md D-016
        case ImageFormat::Bmp:    return L".bmp";
        case ImageFormat::Gif:    return L".gif";
        case ImageFormat::Tiff:   return L".tiff";
        case ImageFormat::JpegXr: return L".jxr";
        case ImageFormat::Heif:   return L".heic";
        case ImageFormat::WebP:   return L".webp";
        case ImageFormat::Avif:   return L".avif";
        case ImageFormat::Unknown:
        default:                  return {};
        }
    }

    std::optional<winrt::guid> EncoderIdFor(ImageFormat format)
    {
        switch (format)
        {
        case ImageFormat::Png:    return Imaging::BitmapEncoder::PngEncoderId();
        case ImageFormat::Jpeg:   return Imaging::BitmapEncoder::JpegEncoderId();
        case ImageFormat::Bmp:    return Imaging::BitmapEncoder::BmpEncoderId();
        case ImageFormat::Gif:    return Imaging::BitmapEncoder::GifEncoderId();
        case ImageFormat::Tiff:   return Imaging::BitmapEncoder::TiffEncoderId();
        case ImageFormat::JpegXr: return Imaging::BitmapEncoder::JpegXREncoderId();
        case ImageFormat::Heif:   return Imaging::BitmapEncoder::HeifEncoderId();

        // WIC に WebP / AVIF のエンコーダは存在しない (CLAUDE.md §4.1)。
        case ImageFormat::WebP:
        case ImageFormat::Avif:
        case ImageFormat::Unknown:
        default:                  return std::nullopt;
        }
    }

    std::optional<winrt::guid> DecoderIdFor(ImageFormat format)
    {
        switch (format)
        {
        case ImageFormat::Png:    return Imaging::BitmapDecoder::PngDecoderId();
        case ImageFormat::Jpeg:   return Imaging::BitmapDecoder::JpegDecoderId();
        case ImageFormat::Bmp:    return Imaging::BitmapDecoder::BmpDecoderId();
        case ImageFormat::Gif:    return Imaging::BitmapDecoder::GifDecoderId();
        case ImageFormat::Tiff:   return Imaging::BitmapDecoder::TiffDecoderId();
        case ImageFormat::JpegXr: return Imaging::BitmapDecoder::JpegXRDecoderId();
        case ImageFormat::Heif:   return Imaging::BitmapDecoder::HeifDecoderId();
        case ImageFormat::WebP:   return Imaging::BitmapDecoder::WebpDecoderId();

        // AVIF には専用のデコーダ ID がない。OS 拡張機能があれば
        // BitmapDecoder の自動判定で読めるため FormatProbe に委ねる。
        case ImageFormat::Avif:
        case ImageFormat::Unknown:
        default:                  return std::nullopt;
        }
    }

    ImageFormat FormatFromEncoderId(winrt::guid const& encoderId) noexcept
    {
        for (ImageFormat const format : kEncodableFormats)
        {
            std::optional<winrt::guid> const id = EncoderIdFor(format);
            if (id.has_value() && id.value() == encoderId)
            {
                return format;
            }
        }

        return ImageFormat::Unknown;
    }
}
