#include "third_party/catch2/catch_amalgamated.hpp"

#include <ConversionOptions.h>

#include <limits>
#include <string>

using Katachi::Core::CollisionPolicy;
using Katachi::Core::ComputeTargetSize;
using Katachi::Core::ConversionOptions;
using Katachi::Core::ImageFormat;
using Katachi::Core::NamingRule;
using Katachi::Core::OptionsError;
using Katachi::Core::PixelSize;
using Katachi::Core::ResizeSpec;
using Katachi::Core::Validate;

// 失敗時に行番号が正しく出るようマクロで書く
#define CHECK_SIZE(expr, expectedWidth, expectedHeight)   \
    do {                                                  \
        auto const actual = (expr);                       \
        REQUIRE(actual.has_value());                      \
        CHECK(actual->Width == (expectedWidth));          \
        CHECK(actual->Height == (expectedHeight));        \
    } while (false)

TEST_CASE("ConversionOptions の既定値", "[ConversionOptions]")
{
    ConversionOptions const options{};

    CHECK(options.TargetFormat == ImageFormat::Unknown);
    CHECK(options.Collision == CollisionPolicy::Rename);      // CLAUDE.md §4.4
    CHECK(options.AlphaBackground == 0xFFFFFFFFu);            // 不透明の白 (§4.2)
    CHECK(options.Resize.MaintainAspectRatio);                // アスペクト比は既定で維持 (§4.2)
    CHECK_FALSE(options.Resize.Width.has_value());
    CHECK_FALSE(options.Resize.Height.has_value());
}

TEST_CASE("エンコーダを持たない出力フォーマットを拒否する", "[ConversionOptions]")
{
    ConversionOptions options{};

    options.TargetFormat = ImageFormat::Png;
    CHECK(Validate(options) == OptionsError::None);

    options.TargetFormat = ImageFormat::WebP;
    CHECK(Validate(options) == OptionsError::UnsupportedTargetFormat);

    options.TargetFormat = ImageFormat::Avif;
    CHECK(Validate(options) == OptionsError::UnsupportedTargetFormat);

    options.TargetFormat = ImageFormat::Unknown;
    CHECK(Validate(options) == OptionsError::UnsupportedTargetFormat);
}

TEST_CASE("品質は 0.0 から 1.0 の範囲に限る", "[ConversionOptions]")
{
    ConversionOptions options{};
    options.TargetFormat = ImageFormat::Jpeg;

    options.JpegQuality = 0.0f;
    CHECK(Validate(options) == OptionsError::None);

    options.JpegQuality = 1.0f;
    CHECK(Validate(options) == OptionsError::None);

    options.JpegQuality = -0.01f;
    CHECK(Validate(options) == OptionsError::InvalidQuality);

    options.JpegQuality = 1.01f;
    CHECK(Validate(options) == OptionsError::InvalidQuality);

    options.JpegQuality = std::numeric_limits<float>::quiet_NaN();
    CHECK(Validate(options) == OptionsError::InvalidQuality);
}

TEST_CASE("リサイズ寸法の 0 と負値を拒否する", "[ConversionOptions]")
{
    ConversionOptions options{};
    options.TargetFormat = ImageFormat::Png;

    // 未指定は正常
    CHECK(Validate(options) == OptionsError::None);

    options.Resize.Width = 1;
    CHECK(Validate(options) == OptionsError::None);

    options.Resize.Width = 0;
    CHECK(Validate(options) == OptionsError::InvalidResizeDimension);

    options.Resize.Width = -100;
    CHECK(Validate(options) == OptionsError::InvalidResizeDimension);

    options.Resize.Width.reset();
    options.Resize.Height = 0;
    CHECK(Validate(options) == OptionsError::InvalidResizeDimension);

    options.Resize.Height = -1;
    CHECK(Validate(options) == OptionsError::InvalidResizeDimension);
}

TEST_CASE("リサイズ未指定なら計算結果は nullopt", "[ConversionOptions]")
{
    ResizeSpec const spec{};
    CHECK_FALSE(ComputeTargetSize(PixelSize{ 800, 600 }, spec).has_value());
}

TEST_CASE("幅のみ指定するとアスペクト比を維持して高さを算出する", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.Width = 400;

    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 400u, 300u);
}

TEST_CASE("高さのみ指定するとアスペクト比を維持して幅を算出する", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.Height = 300;

    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 400u, 300u);
}

TEST_CASE("両方指定かつアスペクト維持なら枠に内接させる", "[ConversionOptions]")
{
    ResizeSpec spec{};

    spec.Width = 400;
    spec.Height = 400;
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 400u, 300u);

    spec.Width = 100;
    spec.Height = 300;
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 100u, 75u);

    // 高さ側が制約になる場合。800x600 を 400x100 の枠に収める。
    spec.Width = 400;
    spec.Height = 100;
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 133u, 100u);

    // 縦長の入力。100x400 を 200x200 の枠に収める。
    spec.Width = 200;
    spec.Height = 200;
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 100, 400 }, spec), 50u, 200u);
}

TEST_CASE("アスペクト非維持なら指定値をそのまま使う", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.MaintainAspectRatio = false;

    spec.Width = 400;
    spec.Height = 400;
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 400u, 400u);
}

TEST_CASE("アスペクト非維持で片側のみ指定すると他方は元の寸法を保つ", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.MaintainAspectRatio = false;

    spec.Width = 400;
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 400u, 600u);

    spec.Width.reset();
    spec.Height = 200;
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 800, 600 }, spec), 800u, 200u);
}

TEST_CASE("元画像より大きい指定は拡大する", "[ConversionOptions]")
{
    // docs/decisions.md D-015: 拡大は抑制せず指定どおり行う
    ResizeSpec spec{};
    spec.Width = 300;

    CHECK_SIZE(ComputeTargetSize(PixelSize{ 100, 50 }, spec), 300u, 150u);
}

TEST_CASE("算出結果は 1px を下回らない", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.Width = 1;

    // 高さは 10 * 1 / 1000 = 0.01 だが 0px は作らない
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 1000, 10 }, spec), 1u, 1u);
}

TEST_CASE("算出結果は四捨五入する", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.Width = 50;

    // 33 * 50 / 100 = 16.5 → 17
    CHECK_SIZE(ComputeTargetSize(PixelSize{ 100, 33 }, spec), 50u, 17u);
}

TEST_CASE("元の寸法が 0 なら計算しない", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.Width = 100;

    CHECK_FALSE(ComputeTargetSize(PixelSize{ 0, 600 }, spec).has_value());
    CHECK_FALSE(ComputeTargetSize(PixelSize{ 800, 0 }, spec).has_value());
}

TEST_CASE("不正なリサイズ指定では計算しない", "[ConversionOptions]")
{
    ResizeSpec spec{};
    spec.Width = 0;
    CHECK_FALSE(ComputeTargetSize(PixelSize{ 800, 600 }, spec).has_value());

    spec.Width = -10;
    CHECK_FALSE(ComputeTargetSize(PixelSize{ 800, 600 }, spec).has_value());
}

TEST_CASE("命名規則の既定は元の名前を維持する", "[ConversionOptions]")
{
    ConversionOptions const options{};

    CHECK(options.Naming.Rule == NamingRule::KeepOriginalName);
    CHECK(options.Naming.Prefix.empty());
}

TEST_CASE("連番のプレフィックスにファイル名として使えない文字を拒否する", "[ConversionOptions]")
{
    ConversionOptions options{};
    options.TargetFormat = ImageFormat::Jpeg;
    options.Naming.Rule = NamingRule::Sequential;

    options.Naming.Prefix = L"変換_conv-";
    CHECK(Validate(options) == OptionsError::None);

    for (wchar_t const invalid : { L'\\', L'/', L':', L'*', L'?', L'"', L'<', L'>', L'|', L'\n' })
    {
        options.Naming.Prefix = std::wstring{ L"a" } + invalid;
        CHECK(Validate(options) == OptionsError::InvalidNamePrefix);
    }

    // 元の名前を維持するときは使わない値なので、不正でも通す。
    options.Naming.Rule = NamingRule::KeepOriginalName;
    CHECK(Validate(options) == OptionsError::None);
}
