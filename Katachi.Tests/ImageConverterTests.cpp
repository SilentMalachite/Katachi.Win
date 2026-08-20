#include "third_party/catch2/catch_amalgamated.hpp"

#include "TestImages.h"

#include <ImageConverter.h>

#include <filesystem>

using Katachi::Core::ConversionErrorKind;
using Katachi::Core::ConversionOptions;
using Katachi::Core::ConversionResult;
using Katachi::Core::ConversionStatus;
using Katachi::Core::Convert;
using Katachi::Core::ImageFormat;
using Katachi::Core::NamingRule;
using Katachi::Core::PixelSize;
using TestImages::TempFolder;

namespace
{
    ConversionOptions To(ImageFormat const format)
    {
        ConversionOptions options;
        options.TargetFormat = format;
        return options;
    }

    size_t FileCount(std::wstring_view const folder)
    {
        size_t count = 0;
        for (auto const& entry : std::filesystem::directory_iterator{ folder })
        {
            count += entry.is_regular_file() ? 1 : 0;
        }
        return count;
    }
}

TEST_CASE("PNG から各フォーマットへ変換でき、出力を再デコードできる", "[ImageConverter]")
{
    ImageFormat const target = GENERATE(ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::Bmp,
                                        ImageFormat::Gif, ImageFormat::Tiff, ImageFormat::JpegXr);
    CAPTURE(static_cast<int>(target));

    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 24, 16 });
    std::wstring const output = folder.Child(std::wstring{ L"out" } +
        std::wstring{ Katachi::Core::DefaultExtension(target) });

    ConversionResult const result = Convert(input, output, false, To(target));

    CHECK(result.Status == ConversionStatus::Succeeded);
    CHECK(result.Error == ConversionErrorKind::None);
    CHECK(result.OutputPath == output);
    REQUIRE(std::filesystem::exists(output));
    CHECK(TestImages::CanDecode(output));
    CHECK(TestImages::ReadSize(output) == PixelSize{ 24, 16 });
}

TEST_CASE("JPEG の品質を下げると出力が小さくなる", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 256, 256 });

    ConversionOptions low = To(ImageFormat::Jpeg);
    low.JpegQuality = 0.1f;
    ConversionOptions high = To(ImageFormat::Jpeg);
    high.JpegQuality = 1.0f;

    std::wstring const lowPath = folder.Child(L"low.jpg");
    std::wstring const highPath = folder.Child(L"high.jpg");

    REQUIRE(Convert(input, lowPath, false, low).Status == ConversionStatus::Succeeded);
    REQUIRE(Convert(input, highPath, false, high).Status == ConversionStatus::Succeeded);

    CHECK(std::filesystem::file_size(lowPath) < std::filesystem::file_size(highPath));
}

TEST_CASE("拡張子と中身が食い違う入力も内容に従って変換する", "[ImageConverter]")
{
    TempFolder const folder;
    // 中身は PNG、名前は .jpg (docs/decisions.md D-021)
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"mislabeled.jpg"), ImageFormat::Png, PixelSize{ 12, 12 });

    ConversionResult const result = Convert(input, folder.Child(L"out.png"), false, To(ImageFormat::Png));

    CHECK(result.Status == ConversionStatus::Succeeded);
    CHECK(TestImages::ReadSize(result.OutputPath) == PixelSize{ 12, 12 });
}

TEST_CASE("幅と高さの両方を指定して縮小する", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 40, 20 });

    ConversionOptions options = To(ImageFormat::Png);
    options.Resize.Width = 10;
    options.Resize.Height = 10;
    options.Resize.MaintainAspectRatio = false;

    std::wstring const output = folder.Child(L"out.png");
    REQUIRE(Convert(input, output, false, options).Status == ConversionStatus::Succeeded);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 10, 10 });
}

TEST_CASE("片側だけの指定はアスペクト比を保って縮小する", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 40, 20 });

    ConversionOptions options = To(ImageFormat::Png);
    options.Resize.Width = 10;

    std::wstring const output = folder.Child(L"out.png");
    REQUIRE(Convert(input, output, false, options).Status == ConversionStatus::Succeeded);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 10, 5 });
}

TEST_CASE("元より大きい指定はそのまま拡大する", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 20, 10 });

    ConversionOptions options = To(ImageFormat::Png);
    options.Resize.Width = 60;  // docs/decisions.md D-015

    std::wstring const output = folder.Child(L"out.png");
    REQUIRE(Convert(input, output, false, options).Status == ConversionStatus::Succeeded);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 60, 30 });
}

TEST_CASE("リサイズ指定が無ければ元の寸法を保つ", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 33, 17 });

    std::wstring const output = folder.Child(L"out.png");
    REQUIRE(Convert(input, output, false, To(ImageFormat::Png)).Status == ConversionStatus::Succeeded);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 33, 17 });
}

TEST_CASE("EXIF で回る画像のリサイズは表示上の寸法で指定する", "[ImageConverter]")
{
    TempFolder const folder;
    // 生の寸法は 40x20、表示上は 20x40。
    std::wstring const input = TestImages::WriteOrientedImage(
        folder.Child(L"rotated.jpg"), ImageFormat::Jpeg, PixelSize{ 40, 20 }, 6);

    ConversionOptions options = To(ImageFormat::Png);
    options.Resize.Width = 10;

    std::wstring const output = folder.Child(L"out.png");
    REQUIRE(Convert(input, output, false, options).Status == ConversionStatus::Succeeded);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 10, 20 });
}

TEST_CASE("アルファを持てない出力では背景色と合成する", "[ImageConverter]")
{
    ImageFormat const target = GENERATE(ImageFormat::Jpeg, ImageFormat::Bmp, ImageFormat::Gif);
    CAPTURE(static_cast<int>(target));

    TempFolder const folder;
    std::wstring const input = TestImages::WriteHalfTransparentImage(
        folder.Child(L"alpha.png"), ImageFormat::Png, PixelSize{ 32, 16 }, 0xFF3366CCu);

    std::wstring const output = folder.Child(std::wstring{ L"out" } +
        std::wstring{ Katachi::Core::DefaultExtension(target) });
    REQUIRE(Convert(input, output, false, To(target)).Status == ConversionStatus::Succeeded);

    // 既定の背景は不透明の白 (ConversionOptions::AlphaBackground)。
    CHECK(TestImages::ColorsClose(TestImages::ReadPixel(output, 24, 8), 0xFFFFFFFFu, 8));
    CHECK(TestImages::ColorsClose(TestImages::ReadPixel(output, 8, 8), 0xFF3366CCu, 8));
}

TEST_CASE("背景色を指定すると透明部分がその色になる", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteHalfTransparentImage(
        folder.Child(L"alpha.png"), ImageFormat::Png, PixelSize{ 32, 16 }, 0xFF3366CCu);

    ConversionOptions options = To(ImageFormat::Jpeg);
    options.AlphaBackground = 0xFFFF0000u;

    std::wstring const output = folder.Child(L"out.jpg");
    REQUIRE(Convert(input, output, false, options).Status == ConversionStatus::Succeeded);

    CHECK(TestImages::ColorsClose(TestImages::ReadPixel(output, 24, 8), 0xFFFF0000u, 8));
}

TEST_CASE("アルファを持てる出力では透明のまま残す", "[ImageConverter]")
{
    ImageFormat const target = GENERATE(ImageFormat::Png, ImageFormat::Tiff);
    CAPTURE(static_cast<int>(target));

    TempFolder const folder;
    std::wstring const input = TestImages::WriteHalfTransparentImage(
        folder.Child(L"alpha.png"), ImageFormat::Png, PixelSize{ 32, 16 }, 0xFF3366CCu);

    std::wstring const output = folder.Child(std::wstring{ L"out" } +
        std::wstring{ Katachi::Core::DefaultExtension(target) });
    REQUIRE(Convert(input, output, false, To(target)).Status == ConversionStatus::Succeeded);

    CHECK((TestImages::ReadPixel(output, 24, 8) >> 24) == 0u);
    CHECK(TestImages::ReadPixel(output, 8, 8) == 0xFF3366CCu);
}

TEST_CASE("不透明な入力は合成しても色が変わらない", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"opaque.png"), ImageFormat::Png, PixelSize{ 16, 16 }, 0xFF3366CCu);

    std::wstring const output = folder.Child(L"out.bmp");
    REQUIRE(Convert(input, output, false, To(ImageFormat::Bmp)).Status == ConversionStatus::Succeeded);

    CHECK(TestImages::ReadPixel(output, 8, 8) == 0xFF3366CCu);
}

TEST_CASE("EXIF の向きをピクセルに焼き込む", "[ImageConverter]")
{
    TempFolder const folder;
    // 40x20 の横長、左上 1/4 が赤。EXIF 6 は「時計回りに 90 度回して表示」。
    std::wstring const input = TestImages::WriteOrientedImage(
        folder.Child(L"rotated.jpg"), ImageFormat::Jpeg, PixelSize{ 40, 20 }, 6);
    REQUIRE(TestImages::ReadSize(input) == PixelSize{ 40, 20 });
    REQUIRE(TestImages::ReadExifOrientation(input) == 6);

    std::wstring const output = folder.Child(L"out.png");
    REQUIRE(Convert(input, output, false, To(ImageFormat::Png)).Status == ConversionStatus::Succeeded);

    // 回した後の寸法で出力され、赤い印は右上に移る。
    CHECK(TestImages::ReadSize(output) == PixelSize{ 20, 40 });
    CHECK(TestImages::ColorsClose(TestImages::ReadPixel(output, 15, 5), 0xFFFF0000u, 24));
    CHECK(TestImages::ColorsClose(TestImages::ReadPixel(output, 5, 35), 0xFF3366CCu, 24));
}

TEST_CASE("出力に向きタグを残さない", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteOrientedImage(
        folder.Child(L"rotated.jpg"), ImageFormat::Jpeg, PixelSize{ 40, 20 }, 6);

    std::wstring const output = folder.Child(L"out.jpg");
    REQUIRE(Convert(input, output, false, To(ImageFormat::Jpeg)).Status == ConversionStatus::Succeeded);

    // 焼き込んだうえに向きタグまで残すと、閲覧側で二重に回ってしまう (CLAUDE.md §4.2)。
    CHECK(TestImages::ReadExifOrientation(output) == 1);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 20, 40 });
}

TEST_CASE("存在しない入力はファイル未検出として返る", "[ImageConverter]")
{
    TempFolder const folder;

    ConversionResult const result = Convert(
        folder.Child(L"missing.png"), folder.Child(L"out.png"), false, To(ImageFormat::Png));

    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(result.Error == ConversionErrorKind::FileNotFound);
}

TEST_CASE("0 バイトの入力は例外を漏らさず失敗として返る", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteZeroByteFile(folder.Child(L"empty.png"));

    ConversionResult const result = Convert(input, folder.Child(L"out.png"), false, To(ImageFormat::Png));

    CAPTURE(static_cast<int>(result.Error), result.RawHresult.value);
    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(result.Error == ConversionErrorKind::UnsupportedFormat);
}

TEST_CASE("ヘッダごと壊れた入力は例外を漏らさず失敗として返る", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteCorruptedFile(folder.Child(L"broken.png"), ImageFormat::Png);

    ConversionResult const result = Convert(input, folder.Child(L"out.png"), false, To(ImageFormat::Png));

    CAPTURE(static_cast<int>(result.Error), result.RawHresult.value);
    CHECK(result.Status == ConversionStatus::Failed);
    // WIC はヘッダを判別できないと「対応するコーデックが無い」と答える。
    CHECK(result.Error == ConversionErrorKind::UnsupportedFormat);
}

TEST_CASE("本体が途中で切れた入力でも例外を漏らさない", "[ImageConverter]")
{
    ImageFormat const source = GENERATE(ImageFormat::Png, ImageFormat::Jpeg);
    CAPTURE(static_cast<int>(source));

    TempFolder const folder;
    std::wstring const input = TestImages::WriteTruncatedFile(
        folder.Child(std::wstring{ L"cut" } + std::wstring{ Katachi::Core::DefaultExtension(source) }), source);

    ConversionResult const result = Convert(input, folder.Child(L"out.png"), false, To(ImageFormat::Png));

    CAPTURE(static_cast<int>(result.Error), result.RawHresult.value);
    // WIC が読めるところまで読んで成功することもある。どちらでも結果は返り、種別は分類済みであること。
    CHECK(result.Status != ConversionStatus::Skipped);
    if (result.Status == ConversionStatus::Failed)
    {
        CHECK(result.Error != ConversionErrorKind::Unknown);
    }
}

TEST_CASE("エンコーダを持たないフォーマットは変換前に弾く", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 8, 8 });

    ConversionResult const result = Convert(input, folder.Child(L"out.webp"), false, To(ImageFormat::WebP));

    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(result.Error == ConversionErrorKind::UnsupportedFormat);
    CHECK(FileCount(folder.Path()) == 1);  // 入力だけ
}

TEST_CASE("範囲外の品質は指定の不正として弾く", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 8, 8 });

    ConversionOptions options = To(ImageFormat::Jpeg);
    options.JpegQuality = 1.5f;

    ConversionResult const result = Convert(input, folder.Child(L"out.jpg"), false, options);

    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(result.Error == ConversionErrorKind::InvalidOptions);
    CHECK(FileCount(folder.Path()) == 1);  // 入力だけ
}

TEST_CASE("0 以下のリサイズ寸法は指定の不正として弾く", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 8, 8 });

    ConversionOptions options = To(ImageFormat::Png);
    options.Resize.Width = 0;

    ConversionResult const result = Convert(input, folder.Child(L"out.png"), false, options);

    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(result.Error == ConversionErrorKind::InvalidOptions);
    CHECK(FileCount(folder.Path()) == 1);
}

TEST_CASE("上書きを許さない場合は既存ファイルを壊さない", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 8, 8 }, 0xFF3366CCu);
    std::wstring const output = TestImages::WriteImage(
        folder.Child(L"out.png"), ImageFormat::Png, PixelSize{ 40, 40 }, 0xFFFF0000u);

    ConversionResult const result = Convert(input, output, false, To(ImageFormat::Png));

    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 40, 40 });
    CHECK(FileCount(folder.Path()) == 2);  // 一時ファイルが残らない
}

TEST_CASE("上書きを許す場合は既存ファイルを置き換える", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 8, 8 });
    std::wstring const output = TestImages::WriteImage(
        folder.Child(L"out.png"), ImageFormat::Png, PixelSize{ 40, 40 });

    ConversionResult const result = Convert(input, output, true, To(ImageFormat::Png));

    CHECK(result.Status == ConversionStatus::Succeeded);
    CHECK(TestImages::ReadSize(output) == PixelSize{ 8, 8 });
    CHECK(FileCount(folder.Path()) == 2);
}

TEST_CASE("失敗しても出力フォルダに一時ファイルを残さない", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteCorruptedFile(folder.Child(L"broken.png"), ImageFormat::Png);

    ConversionResult const result = Convert(input, folder.Child(L"out.png"), false, To(ImageFormat::Png));

    REQUIRE(result.Status == ConversionStatus::Failed);
    CHECK(FileCount(folder.Path()) == 1);  // 入力だけ
    CHECK_FALSE(std::filesystem::exists(folder.Child(L"out.png")));
}

TEST_CASE("ファイル名に使えないプレフィックスは指定の不正として弾く", "[ImageConverter]")
{
    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(L"source.png"), ImageFormat::Png, PixelSize{ 8, 8 });

    ConversionOptions options = To(ImageFormat::Png);
    options.Naming.Rule = NamingRule::Sequential;
    options.Naming.Prefix = L"out:";

    ConversionResult const result = Convert(input, folder.Child(L"out.png"), false, options);

    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(result.Error == ConversionErrorKind::InvalidOptions);
    CHECK(FileCount(folder.Path()) == 1);
}

TEST_CASE("対応フォーマット同士を相互に変換できる", "[ImageConverter]")
{
    // CLAUDE.md §7 の「PNG / JPEG / BMP / GIF / TIFF / JPEG XR の相互変換」。
    // 36 通りすべてを実機のコーデックで通す。
    ImageFormat const source = GENERATE(ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::Bmp,
                                        ImageFormat::Gif, ImageFormat::Tiff, ImageFormat::JpegXr);
    ImageFormat const target = GENERATE(ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::Bmp,
                                        ImageFormat::Gif, ImageFormat::Tiff, ImageFormat::JpegXr);
    CAPTURE(static_cast<int>(source), static_cast<int>(target));

    TempFolder const folder;
    std::wstring const input = TestImages::WriteImage(
        folder.Child(std::wstring{ L"in" } + std::wstring{ Katachi::Core::DefaultExtension(source) }),
        source, PixelSize{ 24, 16 });
    std::wstring const output = folder.Child(
        std::wstring{ L"out" } + std::wstring{ Katachi::Core::DefaultExtension(target) });

    ConversionResult const result = Convert(input, output, false, To(target));

    CHECK(result.Status == ConversionStatus::Succeeded);
    CHECK(result.Error == ConversionErrorKind::None);
    REQUIRE(TestImages::CanDecode(output));
    CHECK(TestImages::ReadSize(output) == PixelSize{ 24, 16 });
}
