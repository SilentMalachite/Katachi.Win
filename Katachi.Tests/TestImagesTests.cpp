#include "third_party/catch2/catch_amalgamated.hpp"

#include "TestImages.h"

#include <filesystem>

using Katachi::Core::ImageFormat;
using Katachi::Core::PixelSize;
using TestImages::TempFolder;

// このファイルはヘルパ自身の健全性を確かめる。
// ImageConverter のテストはこれらが正しく動くことを前提にする。

TEST_CASE("一時フォルダはスコープを抜けると消える", "[TestImages]")
{
    std::wstring path;
    {
        TempFolder const folder;
        path = folder.Path();
        CHECK(std::filesystem::is_directory(path));
        TestImages::WriteImage(folder.Child(L"a.png"), ImageFormat::Png, PixelSize{ 4, 4 });
    }

    CHECK_FALSE(std::filesystem::exists(path));
}

TEST_CASE("生成した PNG は寸法と色を保って読み直せる", "[TestImages]")
{
    TempFolder const folder;
    std::wstring const path = TestImages::WriteImage(
        folder.Child(L"solid.png"), ImageFormat::Png, PixelSize{ 8, 5 }, 0xFF3366CCu);

    CHECK(TestImages::CanDecode(path));
    CHECK(TestImages::ReadSize(path) == PixelSize{ 8, 5 });
    CHECK(TestImages::ReadPixel(path, 0, 0) == 0xFF3366CCu);
}

TEST_CASE("JPEG は非可逆なので許容誤差つきで比較する", "[TestImages]")
{
    TempFolder const folder;
    std::wstring const path = TestImages::WriteImage(
        folder.Child(L"solid.jpg"), ImageFormat::Jpeg, PixelSize{ 16, 16 }, 0xFF3366CCu);

    CHECK(TestImages::ColorsClose(TestImages::ReadPixel(path, 8, 8), 0xFF3366CCu, 4));
}

TEST_CASE("半透明画像は透明部分のアルファを保つ", "[TestImages]")
{
    TempFolder const folder;
    std::wstring const path = TestImages::WriteHalfTransparentImage(
        folder.Child(L"alpha.png"), ImageFormat::Png, PixelSize{ 8, 4 }, 0xFF3366CCu);

    CHECK(TestImages::ReadPixel(path, 1, 1) == 0xFF3366CCu);
    CHECK((TestImages::ReadPixel(path, 6, 1) >> 24) == 0u);
}

TEST_CASE("0 バイトファイルはデコードできない", "[TestImages]")
{
    TempFolder const folder;
    std::wstring const path = TestImages::WriteZeroByteFile(folder.Child(L"empty.png"));

    CHECK(std::filesystem::file_size(path) == 0u);
    CHECK_FALSE(TestImages::CanDecode(path));
}

TEST_CASE("ヘッダごと壊したファイルはデコードできない", "[TestImages]")
{
    TempFolder const folder;
    std::wstring const path = TestImages::WriteCorruptedFile(folder.Child(L"broken.png"), ImageFormat::Png);

    CHECK(std::filesystem::file_size(path) > 0u);
    CHECK_FALSE(TestImages::CanDecode(path));
}

TEST_CASE("本体を切り落としたファイルはヘッダから寸法だけは読める", "[TestImages]")
{
    TempFolder const folder;
    std::wstring const path = TestImages::WriteTruncatedFile(folder.Child(L"cut.png"), ImageFormat::Png);

    CHECK(std::filesystem::file_size(path) > 0u);
    CHECK(TestImages::ReadSize(path) == PixelSize{ 256, 256 });
}

TEST_CASE("拡張子と中身が食い違うファイルも内容に従って読める", "[TestImages]")
{
    TempFolder const folder;
    // 中身は PNG、名前は .jpg (docs/decisions.md D-021)
    std::wstring const path = TestImages::WriteImage(
        folder.Child(L"mislabeled.jpg"), ImageFormat::Png, PixelSize{ 6, 6 });

    CHECK(TestImages::CanDecode(path));
    CHECK(TestImages::ReadSize(path) == PixelSize{ 6, 6 });
}
