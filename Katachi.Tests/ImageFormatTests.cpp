#include "third_party/catch2/catch_amalgamated.hpp"

#include <ImageFormat.h>

#include <winrt/Windows.Graphics.Imaging.h>

#include <algorithm>
#include <array>
#include <string>
#include <vector>

using Katachi::Core::ImageFormat;
using Katachi::Core::FormatFromExtension;
using Katachi::Core::DefaultExtension;
using Katachi::Core::EncoderIdFor;
using Katachi::Core::DecoderIdFor;
using Katachi::Core::FormatFromEncoderId;

namespace
{
    // Unknown を除く全フォーマット
    constexpr std::array kAllFormats{
        ImageFormat::Png,  ImageFormat::Jpeg,   ImageFormat::Bmp,
        ImageFormat::Gif,  ImageFormat::Tiff,   ImageFormat::JpegXr,
        ImageFormat::Heif, ImageFormat::WebP,   ImageFormat::Avif,
    };

    // Windows SDK にエンコーダ ID が存在するフォーマット
    constexpr std::array kEncodableFormats{
        ImageFormat::Png,  ImageFormat::Jpeg, ImageFormat::Bmp,
        ImageFormat::Gif,  ImageFormat::Tiff, ImageFormat::JpegXr,
        ImageFormat::Heif,
    };
}

TEST_CASE("代表的な拡張子からフォーマットを判定する", "[ImageFormat]")
{
    CHECK(FormatFromExtension(L".png") == ImageFormat::Png);
    CHECK(FormatFromExtension(L".jpg") == ImageFormat::Jpeg);
    CHECK(FormatFromExtension(L".bmp") == ImageFormat::Bmp);
    CHECK(FormatFromExtension(L".gif") == ImageFormat::Gif);
    CHECK(FormatFromExtension(L".tiff") == ImageFormat::Tiff);
    CHECK(FormatFromExtension(L".jxr") == ImageFormat::JpegXr);
    CHECK(FormatFromExtension(L".heic") == ImageFormat::Heif);
    CHECK(FormatFromExtension(L".webp") == ImageFormat::WebP);
    CHECK(FormatFromExtension(L".avif") == ImageFormat::Avif);
}

TEST_CASE("拡張子判定は大文字小文字と先頭ドットの有無を吸収する", "[ImageFormat]")
{
    CHECK(FormatFromExtension(L".PNG") == ImageFormat::Png);
    CHECK(FormatFromExtension(L"PNG") == ImageFormat::Png);
    CHECK(FormatFromExtension(L"png") == ImageFormat::Png);
    CHECK(FormatFromExtension(L".JpEg") == ImageFormat::Jpeg);
}

TEST_CASE("別名の拡張子を同一フォーマットに寄せる", "[ImageFormat]")
{
    CHECK(FormatFromExtension(L".jpeg") == ImageFormat::Jpeg);
    CHECK(FormatFromExtension(L".jpe") == ImageFormat::Jpeg);
    CHECK(FormatFromExtension(L".jfif") == ImageFormat::Jpeg);
    CHECK(FormatFromExtension(L".tif") == ImageFormat::Tiff);
    CHECK(FormatFromExtension(L".wdp") == ImageFormat::JpegXr);
    CHECK(FormatFromExtension(L".hdp") == ImageFormat::JpegXr);
    CHECK(FormatFromExtension(L".heif") == ImageFormat::Heif);
}

TEST_CASE("未知の拡張子は Unknown になる", "[ImageFormat]")
{
    CHECK(FormatFromExtension(L".txt") == ImageFormat::Unknown);
    CHECK(FormatFromExtension(L"") == ImageFormat::Unknown);
    CHECK(FormatFromExtension(L".") == ImageFormat::Unknown);
    CHECK(FormatFromExtension(L".pn") == ImageFormat::Unknown);
    CHECK(FormatFromExtension(L".pngx") == ImageFormat::Unknown);
    CHECK(FormatFromExtension(L".jpg.txt") == ImageFormat::Unknown);
}

TEST_CASE("既定の拡張子を返す", "[ImageFormat]")
{
    CHECK(DefaultExtension(ImageFormat::Png) == L".png");
    CHECK(DefaultExtension(ImageFormat::Jpeg) == L".jpg");
    CHECK(DefaultExtension(ImageFormat::Bmp) == L".bmp");
    CHECK(DefaultExtension(ImageFormat::Gif) == L".gif");
    CHECK(DefaultExtension(ImageFormat::Tiff) == L".tiff");
    CHECK(DefaultExtension(ImageFormat::JpegXr) == L".jxr");
    CHECK(DefaultExtension(ImageFormat::Heif) == L".heic");
    CHECK(DefaultExtension(ImageFormat::WebP) == L".webp");
    CHECK(DefaultExtension(ImageFormat::Avif) == L".avif");
    CHECK(DefaultExtension(ImageFormat::Unknown).empty());
}

TEST_CASE("既定の拡張子は必ず元のフォーマットに戻る", "[ImageFormat]")
{
    for (ImageFormat const format : kAllFormats)
    {
        CHECK(FormatFromExtension(DefaultExtension(format)) == format);
    }
}

TEST_CASE("エンコーダを持たないフォーマットは nullopt を返す", "[ImageFormat]")
{
    // WebP を出力候補に出さないための根拠 (CLAUDE.md §4.1 / §7)
    CHECK_FALSE(EncoderIdFor(ImageFormat::WebP).has_value());
    CHECK_FALSE(EncoderIdFor(ImageFormat::Avif).has_value());
    CHECK_FALSE(EncoderIdFor(ImageFormat::Unknown).has_value());
}

TEST_CASE("エンコーダ ID は Windows SDK の値と一致する", "[ImageFormat]")
{
    using winrt::Windows::Graphics::Imaging::BitmapEncoder;

    CHECK(EncoderIdFor(ImageFormat::Png) == BitmapEncoder::PngEncoderId());
    CHECK(EncoderIdFor(ImageFormat::Jpeg) == BitmapEncoder::JpegEncoderId());
    CHECK(EncoderIdFor(ImageFormat::Bmp) == BitmapEncoder::BmpEncoderId());
    CHECK(EncoderIdFor(ImageFormat::Gif) == BitmapEncoder::GifEncoderId());
    CHECK(EncoderIdFor(ImageFormat::Tiff) == BitmapEncoder::TiffEncoderId());
    CHECK(EncoderIdFor(ImageFormat::JpegXr) == BitmapEncoder::JpegXREncoderId());
    CHECK(EncoderIdFor(ImageFormat::Heif) == BitmapEncoder::HeifEncoderId());
}

TEST_CASE("エンコーダ ID からフォーマットへ往復できる", "[ImageFormat]")
{
    for (ImageFormat const format : kEncodableFormats)
    {
        auto const encoderId = EncoderIdFor(format);
        REQUIRE(encoderId.has_value());
        CHECK(FormatFromEncoderId(*encoderId) == format);
    }
}

TEST_CASE("未知の GUID は Unknown に落ちる", "[ImageFormat]")
{
    CHECK(FormatFromEncoderId(winrt::guid{}) == ImageFormat::Unknown);
}

TEST_CASE("デコーダ ID は WebP を含み AVIF を含まない", "[ImageFormat]")
{
    using winrt::Windows::Graphics::Imaging::BitmapDecoder;

    // WebP は入力に取れる (CLAUDE.md §4.1 / §7)
    CHECK(DecoderIdFor(ImageFormat::WebP) == BitmapDecoder::WebpDecoderId());
    CHECK(DecoderIdFor(ImageFormat::Png) == BitmapDecoder::PngDecoderId());

    // AVIF は Windows SDK に専用のデコーダ ID がない。
    // OS 拡張機能が入っていれば BitmapDecoder の自動判定で読めるため、
    // 対応可否の判断は FormatProbe (Phase 3) に委ねる。
    CHECK_FALSE(DecoderIdFor(ImageFormat::Avif).has_value());
    CHECK_FALSE(DecoderIdFor(ImageFormat::Unknown).has_value());
}

TEST_CASE("アルファを保持できるフォーマットを区別する", "[ImageFormat]")
{
    // docs/decisions.md D-019
    CHECK(Katachi::Core::SupportsAlpha(ImageFormat::Png));
    CHECK(Katachi::Core::SupportsAlpha(ImageFormat::Tiff));
    CHECK(Katachi::Core::SupportsAlpha(ImageFormat::JpegXr));
    CHECK(Katachi::Core::SupportsAlpha(ImageFormat::Heif));

    CHECK_FALSE(Katachi::Core::SupportsAlpha(ImageFormat::Jpeg));
    CHECK_FALSE(Katachi::Core::SupportsAlpha(ImageFormat::Bmp));
    CHECK_FALSE(Katachi::Core::SupportsAlpha(ImageFormat::Gif));
    CHECK_FALSE(Katachi::Core::SupportsAlpha(ImageFormat::Unknown));
}

TEST_CASE("KnownExtensions は入力として受け付ける拡張子をすべて返す", "[ImageFormat]")
{
    std::vector<std::wstring> const jpeg = Katachi::Core::KnownExtensions(ImageFormat::Jpeg);

    auto const has = [&jpeg](std::wstring_view const extension)
    {
        return std::find(jpeg.begin(), jpeg.end(), extension) != jpeg.end();
    };

    CHECK(has(L".jpg"));
    CHECK(has(L".jpeg"));
    CHECK(has(L".jpe"));
    CHECK(has(L".jfif"));
    CHECK_FALSE(has(L".png"));
}

TEST_CASE("KnownExtensions が返す拡張子は元のフォーマットに戻る", "[ImageFormat]")
{
    ImageFormat const format = GENERATE(ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::Bmp,
                                        ImageFormat::Gif, ImageFormat::Tiff, ImageFormat::JpegXr,
                                        ImageFormat::Heif, ImageFormat::WebP, ImageFormat::Avif);
    CAPTURE(static_cast<int>(format));

    std::vector<std::wstring> const extensions = Katachi::Core::KnownExtensions(format);
    REQUIRE_FALSE(extensions.empty());

    for (std::wstring const& extension : extensions)
    {
        CAPTURE(extension);
        CHECK(extension.front() == L'.');
        CHECK(Katachi::Core::FormatFromExtension(extension) == format);
    }

    // 既定の出力拡張子も候補に含まれる。
    CHECK(std::find(extensions.begin(), extensions.end(),
                    Katachi::Core::DefaultExtension(format)) != extensions.end());
}

TEST_CASE("KnownExtensions は Unknown に対して空を返す", "[ImageFormat]")
{
    CHECK(Katachi::Core::KnownExtensions(ImageFormat::Unknown).empty());
}

TEST_CASE("デコーダ ID は各フォーマットの WIC の ID に対応する", "[ImageFormat]")
{
    using winrt::Windows::Graphics::Imaging::BitmapDecoder;

    CHECK(DecoderIdFor(ImageFormat::Jpeg) == BitmapDecoder::JpegDecoderId());
    CHECK(DecoderIdFor(ImageFormat::Bmp) == BitmapDecoder::BmpDecoderId());
    CHECK(DecoderIdFor(ImageFormat::Gif) == BitmapDecoder::GifDecoderId());
    CHECK(DecoderIdFor(ImageFormat::Tiff) == BitmapDecoder::TiffDecoderId());
    CHECK(DecoderIdFor(ImageFormat::JpegXr) == BitmapDecoder::JpegXRDecoderId());
    CHECK(DecoderIdFor(ImageFormat::Heif) == BitmapDecoder::HeifDecoderId());
}
