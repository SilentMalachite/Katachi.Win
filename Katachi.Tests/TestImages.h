#pragma once

// テスト用の画像はリポジトリに置かず、BitmapEncoder で生成する (CLAUDE.md §5)。
// ここは Katachi.Tests 内のヘルパであり、Katachi.Core の一部ではない。

#include <ConversionOptions.h>
#include <ImageFormat.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace TestImages
{
    // %TEMP% 配下に一意なフォルダを作り、スコープを抜けたら中身ごと消す。
    class TempFolder
    {
    public:
        TempFolder();
        ~TempFolder();

        TempFolder(TempFolder const&) = delete;
        TempFolder& operator=(TempFolder const&) = delete;

        std::wstring const& Path() const noexcept { return m_path; }

        // フォルダ内のファイルパスを組み立てる。ファイルは作らない。
        std::wstring Child(std::wstring_view name) const;

    private:
        std::wstring m_path;
    };

    inline constexpr uint32_t DefaultFill = 0xFF3366CCu;  // 0xAARRGGBB

    // 単色で塗った画像を format のエンコーダで書く。
    // 拡張子は path に従うだけで内容には影響しない(D-021 の偽装ファイルもこれで作る)。
    std::wstring WriteImage(std::wstring_view path,
                            Katachi::Core::ImageFormat format,
                            Katachi::Core::PixelSize size,
                            uint32_t fillArgb = DefaultFill);

    // 左半分を fillArgb、右半分を完全な透明にした画像。アルファ合成の検証に使う。
    std::wstring WriteHalfTransparentImage(std::wstring_view path,
                                           Katachi::Core::ImageFormat format,
                                           Katachi::Core::PixelSize size,
                                           uint32_t fillArgb = DefaultFill);

    // 左上 1/4 を markArgb、残りを DefaultFill で塗り、EXIF の向きタグを付けた画像。
    // exifOrientation は EXIF の値 (1=通常, 6=時計回り 90 度で表示)。
    std::wstring WriteOrientedImage(std::wstring_view path,
                                    Katachi::Core::ImageFormat format,
                                    Katachi::Core::PixelSize size,
                                    uint16_t exifOrientation,
                                    uint32_t markArgb = 0xFFFF0000u);

    std::wstring WriteZeroByteFile(std::wstring_view path);

    // ヘッダごと壊してデコーダに判別できなくしたファイル。
    std::wstring WriteCorruptedFile(std::wstring_view path, Katachi::Core::ImageFormat format);

    // ヘッダは正しく、本体が途中で切れたファイル。
    // WIC は寛容なため、これがデコードできるかどうかはコーデック次第。
    std::wstring WriteTruncatedFile(std::wstring_view path, Katachi::Core::ImageFormat format);

    bool CanDecode(std::wstring_view path);

    Katachi::Core::PixelSize ReadSize(std::wstring_view path);

    // EXIF の向き。タグが無ければ 1 (通常) を返す。
    uint16_t ReadExifOrientation(std::wstring_view path);

    // 0xAARRGGBB。アルファは非乗算 (Straight) で返す。
    uint32_t ReadPixel(std::wstring_view path, uint32_t x, uint32_t y);

    // GIF のパレット化や JPEG の非可逆圧縮による誤差を許容して比較する。
    bool ColorsClose(uint32_t left, uint32_t right, int tolerance);
}
