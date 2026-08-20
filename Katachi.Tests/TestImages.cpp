#include "TestImages.h"

// COM のプリミティブを winrt より先に入れる。IMemoryBufferByteAccess 相当を自前で宣言するため。
#include <unknwn.h>
#include <windows.h>

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <stdexcept>
#include <vector>

using Katachi::Core::ImageFormat;
using Katachi::Core::PixelSize;

namespace Imaging = winrt::Windows::Graphics::Imaging;
namespace Storage = winrt::Windows::Storage;

// SoftwareBitmap のピクセルに触るための COM インターフェイス。
// SDK の ABI ヘッダを持ち込まずに済むよう、ここで宣言する。
struct __declspec(uuid("5b0d3235-4dba-4d44-865e-8f1d0e4fd04d")) __declspec(novtable)
IMemoryBufferByteAccessLocal : ::IUnknown
{
    virtual HRESULT __stdcall GetBuffer(uint8_t** value, uint32_t* capacity) = 0;
};

namespace
{
    // QueryInterface を直に呼ぶ。ローカル宣言の COM 型では winrt の as<> が使えないため。
    uint8_t* BufferBytes(winrt::Windows::Foundation::IMemoryBufferReference const& reference)
    {
        winrt::com_ptr<IMemoryBufferByteAccessLocal> access;
        winrt::check_hresult(winrt::get_unknown(reference)->QueryInterface(
            __uuidof(IMemoryBufferByteAccessLocal), access.put_void()));

        uint8_t* data{};
        uint32_t capacity{};
        winrt::check_hresult(access->GetBuffer(&data, &capacity));
        return data;
    }

    winrt::guid RequireEncoderId(ImageFormat const format)
    {
        std::optional<winrt::guid> const id = Katachi::Core::EncoderIdFor(format);
        if (!id.has_value())
        {
            throw std::logic_error{ "テスト画像の生成に使えないフォーマットが指定された" };
        }
        return id.value();
    }

    // 既存の内容を捨てて書き込み用のストリームを開く。
    Storage::Streams::IRandomAccessStream OpenForWrite(std::wstring_view const path)
    {
        {
            std::ofstream const truncate{ std::filesystem::path{ path }, std::ios::binary | std::ios::trunc };
        }

        Storage::StorageFile const file =
            Storage::StorageFile::GetFileFromPathAsync(winrt::hstring{ path }).get();
        Storage::Streams::IRandomAccessStream stream =
            file.OpenAsync(Storage::FileAccessMode::ReadWrite).get();
        stream.Size(0);
        return stream;
    }

    Imaging::BitmapDecoder OpenDecoder(std::wstring_view const path)
    {
        Storage::StorageFile const file =
            Storage::StorageFile::GetFileFromPathAsync(winrt::hstring{ path }).get();
        Storage::Streams::IRandomAccessStream const stream =
            file.OpenAsync(Storage::FileAccessMode::Read).get();
        return Imaging::BitmapDecoder::CreateAsync(stream).get();
    }

    constexpr uint8_t Premultiply(uint8_t const channel, uint8_t const alpha) noexcept
    {
        return static_cast<uint8_t>((static_cast<uint32_t>(channel) * alpha + 127u) / 255u);
    }

    // ピクセルごとの色 (0xAARRGGBB) を返す関数で塗った BGRA8 (乗算済みアルファ) のビットマップ。
    Imaging::SoftwareBitmap CreateBitmap(PixelSize const size,
                                         std::function<uint32_t(int32_t, int32_t)> const& colorAt)
    {
        Imaging::SoftwareBitmap bitmap{
            Imaging::BitmapPixelFormat::Bgra8, static_cast<int32_t>(size.Width),
            static_cast<int32_t>(size.Height), Imaging::BitmapAlphaMode::Premultiplied };

        Imaging::BitmapBuffer const buffer = bitmap.LockBuffer(Imaging::BitmapBufferAccessMode::Write);
        winrt::Windows::Foundation::IMemoryBufferReference const reference = buffer.CreateReference();

        uint8_t* const data = BufferBytes(reference);
        Imaging::BitmapPlaneDescription const plane = buffer.GetPlaneDescription(0);

        for (int32_t y = 0; y < plane.Height; ++y)
        {
            for (int32_t x = 0; x < plane.Width; ++x)
            {
                uint32_t const argb = colorAt(x, y);
                uint8_t const alpha = static_cast<uint8_t>((argb >> 24) & 0xFFu);

                uint8_t* const pixel = data + plane.StartIndex + y * plane.Stride + x * 4;
                pixel[0] = Premultiply(static_cast<uint8_t>(argb & 0xFFu), alpha);
                pixel[1] = Premultiply(static_cast<uint8_t>((argb >> 8) & 0xFFu), alpha);
                pixel[2] = Premultiply(static_cast<uint8_t>((argb >> 16) & 0xFFu), alpha);
                pixel[3] = alpha;
            }
        }

        reference.Close();
        buffer.Close();
        return bitmap;
    }

    // exifOrientation が 1 以外なら System.Photo.Orientation を書き込む。
    std::wstring Encode(std::wstring_view const path, ImageFormat const format,
                        Imaging::SoftwareBitmap const& bitmap, uint16_t const exifOrientation = 1)
    {
        Storage::Streams::IRandomAccessStream const stream = OpenForWrite(path);
        Imaging::BitmapEncoder const encoder =
            Imaging::BitmapEncoder::CreateAsync(RequireEncoderId(format), stream).get();
        encoder.SetSoftwareBitmap(bitmap);

        if (exifOrientation != 1)
        {
            Imaging::BitmapPropertySet properties;
            properties.Insert(L"System.Photo.Orientation",
                Imaging::BitmapTypedValue{ winrt::box_value(exifOrientation),
                                           winrt::Windows::Foundation::PropertyType::UInt16 });
            encoder.BitmapProperties().SetPropertiesAsync(properties).get();
        }

        encoder.FlushAsync().get();
        stream.Close();
        return std::wstring{ path };
    }
}

namespace TestImages
{
    TempFolder::TempFolder()
    {
        static std::atomic<uint32_t> counter{ 0 };

        std::filesystem::path folder = std::filesystem::temp_directory_path() / L"katachi-tests";
        folder /= std::to_wstring(::GetCurrentProcessId()) + L"-" + std::to_wstring(counter.fetch_add(1));

        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        m_path = folder.wstring();
    }

    TempFolder::~TempFolder()
    {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }

    std::wstring TempFolder::Child(std::wstring_view const name) const
    {
        return (std::filesystem::path{ m_path } / name).wstring();
    }

    std::wstring WriteImage(std::wstring_view const path, ImageFormat const format,
                            PixelSize const size, uint32_t const fillArgb)
    {
        return Encode(path, format, CreateBitmap(size, [fillArgb](int32_t, int32_t) { return fillArgb; }));
    }

    std::wstring WriteHalfTransparentImage(std::wstring_view const path, ImageFormat const format,
                                           PixelSize const size, uint32_t const fillArgb)
    {
        int32_t const half = static_cast<int32_t>(size.Width) / 2;
        return Encode(path, format, CreateBitmap(size, [fillArgb, half](int32_t const x, int32_t) {
            return x >= half ? 0x00000000u : fillArgb;
        }));
    }

    std::wstring WriteOrientedImage(std::wstring_view const path, ImageFormat const format,
                                    PixelSize const size, uint16_t const exifOrientation,
                                    uint32_t const markArgb)
    {
        int32_t const halfWidth = static_cast<int32_t>(size.Width) / 2;
        int32_t const halfHeight = static_cast<int32_t>(size.Height) / 2;

        Imaging::SoftwareBitmap const bitmap = CreateBitmap(size,
            [halfWidth, halfHeight, markArgb](int32_t const x, int32_t const y) {
                return (x < halfWidth && y < halfHeight) ? markArgb : DefaultFill;
            });

        return Encode(path, format, bitmap, exifOrientation);
    }

    std::wstring WriteZeroByteFile(std::wstring_view const path)
    {
        std::ofstream const file{ std::filesystem::path{ path }, std::ios::binary | std::ios::trunc };
        return std::wstring{ path };
    }

    std::wstring WriteCorruptedFile(std::wstring_view const path, ImageFormat const format)
    {
        // 小さい画像にして、署名や IHDR 相当のヘッダごと潰れるようにする。
        WriteImage(path, format, PixelSize{ 32, 32 });

        std::filesystem::path const file{ path };
        auto const size = static_cast<std::streamoff>(std::filesystem::file_size(file));
        std::streamoff const keep = size / 4;

        std::fstream stream{ file, std::ios::binary | std::ios::in | std::ios::out };
        stream.seekp(keep);
        std::vector<char> const garbage(static_cast<size_t>(size - keep), static_cast<char>(0xA5));
        stream.write(garbage.data(), static_cast<std::streamsize>(garbage.size()));

        return std::wstring{ path };
    }

    std::wstring WriteTruncatedFile(std::wstring_view const path, ImageFormat const format)
    {
        WriteImage(path, format, PixelSize{ 256, 256 });

        std::filesystem::path const file{ path };
        auto const size = std::filesystem::file_size(file);
        std::filesystem::resize_file(file, size / 3);  // ヘッダは無傷のまま本体を欠く

        return std::wstring{ path };
    }

    bool CanDecode(std::wstring_view const path)
    {
        try
        {
            Imaging::BitmapDecoder const decoder = OpenDecoder(path);
            Imaging::SoftwareBitmap const bitmap = decoder.GetSoftwareBitmapAsync().get();
            return bitmap != nullptr;
        }
        catch (winrt::hresult_error const&)
        {
            return false;
        }
    }

    PixelSize ReadSize(std::wstring_view const path)
    {
        Imaging::BitmapDecoder const decoder = OpenDecoder(path);
        return PixelSize{ decoder.PixelWidth(), decoder.PixelHeight() };
    }

    uint16_t ReadExifOrientation(std::wstring_view const path)
    {
        Imaging::BitmapDecoder const decoder = OpenDecoder(path);

        try
        {
            auto const keys = winrt::single_threaded_vector<winrt::hstring>(
                { winrt::hstring{ L"System.Photo.Orientation" } });
            Imaging::BitmapPropertySet const properties =
                decoder.BitmapProperties().GetPropertiesAsync(keys).get();

            if (properties.HasKey(L"System.Photo.Orientation"))
            {
                return winrt::unbox_value<uint16_t>(properties.Lookup(L"System.Photo.Orientation").Value());
            }
        }
        catch (winrt::hresult_error const&)
        {
            // メタデータを持てないフォーマットは「向き無し」と同じ扱いでよい。
        }

        return 1;
    }

    uint32_t ReadPixel(std::wstring_view const path, uint32_t const x, uint32_t const y)
    {
        Imaging::BitmapDecoder const decoder = OpenDecoder(path);
        Imaging::SoftwareBitmap const bitmap = decoder.GetSoftwareBitmapAsync(
            Imaging::BitmapPixelFormat::Bgra8, Imaging::BitmapAlphaMode::Straight).get();

        Imaging::BitmapBuffer const buffer = bitmap.LockBuffer(Imaging::BitmapBufferAccessMode::Read);
        winrt::Windows::Foundation::IMemoryBufferReference const reference = buffer.CreateReference();

        uint8_t const* const data = BufferBytes(reference);

        Imaging::BitmapPlaneDescription const plane = buffer.GetPlaneDescription(0);
        uint8_t const* const pixel = data + plane.StartIndex
            + static_cast<int32_t>(y) * plane.Stride + static_cast<int32_t>(x) * 4;

        uint32_t const argb = (static_cast<uint32_t>(pixel[3]) << 24)
            | (static_cast<uint32_t>(pixel[2]) << 16)
            | (static_cast<uint32_t>(pixel[1]) << 8)
            | static_cast<uint32_t>(pixel[0]);

        reference.Close();
        buffer.Close();
        return argb;
    }

    bool ColorsClose(uint32_t const left, uint32_t const right, int const tolerance)
    {
        for (int shift = 0; shift <= 24; shift += 8)
        {
            int const a = static_cast<int>((left >> shift) & 0xFFu);
            int const b = static_cast<int>((right >> shift) & 0xFFu);
            if (std::abs(a - b) > tolerance)
            {
                return false;
            }
        }
        return true;
    }
}
