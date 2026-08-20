#include "pch.h"

#include "ImageConverter.h"

// SoftwareBitmap のピクセルに触るための COM プリミティブ。
#include <unknwn.h>
#include <windows.h>
#include <winerror.h>

#include <filesystem>

// SoftwareBitmap のピクセルへの直接アクセス。
// SDK の ABI ヘッダを持ち込まずに済むよう、ここで宣言する。
struct __declspec(uuid("5b0d3235-4dba-4d44-865e-8f1d0e4fd04d")) __declspec(novtable)
IMemoryBufferByteAccessLocal : ::IUnknown
{
    virtual HRESULT __stdcall GetBuffer(uint8_t** value, uint32_t* capacity) = 0;
};

namespace Katachi::Core
{
    namespace
    {
        namespace Imaging = winrt::Windows::Graphics::Imaging;
        namespace Storage = winrt::Windows::Storage;

        // 出力の途中経過をユーザーに見せないための拡張子 (docs/decisions.md D-020)。
        constexpr std::wstring_view kTempSuffix = L".katachi-tmp";

        // ローカル宣言の COM 型では winrt の as<> が使えないため QueryInterface を直に呼ぶ。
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

        ConversionErrorKind KindFor(OptionsError const error) noexcept
        {
            switch (error)
            {
            case OptionsError::UnsupportedTargetFormat:
                return ConversionErrorKind::UnsupportedFormat;

            // 指定そのものが不正なケース (docs/decisions.md D-023)。
            case OptionsError::InvalidQuality:
            case OptionsError::InvalidResizeDimension:
            case OptionsError::InvalidNamePrefix:
                return ConversionErrorKind::InvalidOptions;

            case OptionsError::None:
            default:
                return ConversionErrorKind::Unknown;
            }
        }

        // ImageQuality を解釈するのは非可逆系のエンコーダだけ。
        // 他のフォーマットに渡すとプロパティ未対応で失敗する。
        constexpr bool UsesQuality(ImageFormat const format) noexcept
        {
            return format == ImageFormat::Jpeg
                || format == ImageFormat::JpegXr
                || format == ImageFormat::Heif;
        }

        Imaging::BitmapPropertySet EncoderProperties(ConversionOptions const& options)
        {
            Imaging::BitmapPropertySet properties;
            if (UsesQuality(options.TargetFormat))
            {
                properties.Insert(L"ImageQuality",
                    Imaging::BitmapTypedValue{ winrt::box_value(options.JpegQuality),
                                               winrt::Windows::Foundation::PropertyType::Single });
            }
            return properties;
        }

        // リサイズは表示上の寸法 (EXIF 適用後) で指定する。
        // BitmapTransform の拡縮は向きの適用より前に効くため、
        // 軸が入れ替わる向きでは幅と高さを入れ替えて渡す。
        Imaging::BitmapTransform BuildTransform(Imaging::BitmapDecoder const& decoder,
                                                ResizeSpec const& resize)
        {
            Imaging::BitmapTransform transform;

            PixelSize const oriented{ decoder.OrientedPixelWidth(), decoder.OrientedPixelHeight() };
            std::optional<PixelSize> const target = ComputeTargetSize(oriented, resize);
            if (!target.has_value())
            {
                return transform;
            }

            bool const swapsAxes = decoder.OrientedPixelWidth() != decoder.PixelWidth();
            transform.ScaledWidth(swapsAxes ? target->Height : target->Width);
            transform.ScaledHeight(swapsAxes ? target->Width : target->Height);
            transform.InterpolationMode(Imaging::BitmapInterpolationMode::Fant);
            return transform;
        }

        // EXIF の向きをピクセルに焼き込んで取り出す。出力側に向きタグは付けない (§4.2)。
        Imaging::SoftwareBitmap DecodePixels(std::wstring_view const inputPath,
                                             ConversionOptions const& options)
        {
            Storage::StorageFile const file =
                Storage::StorageFile::GetFileFromPathAsync(winrt::hstring{ inputPath }).get();
            Storage::Streams::IRandomAccessStream const stream =
                file.OpenAsync(Storage::FileAccessMode::Read).get();
            Imaging::BitmapDecoder const decoder = Imaging::BitmapDecoder::CreateAsync(stream).get();

            return decoder.GetSoftwareBitmapAsync(
                Imaging::BitmapPixelFormat::Bgra8,
                Imaging::BitmapAlphaMode::Premultiplied,
                BuildTransform(decoder, options.Resize),
                Imaging::ExifOrientationMode::RespectExifOrientation,
                Imaging::ColorManagementMode::ColorManageToSRgb).get();
        }

        constexpr uint8_t Blend(uint8_t const source, uint8_t const background, uint32_t const inverseAlpha) noexcept
        {
            // source は乗算済みなので、背景を残りのアルファぶんだけ足せばよい。
            return static_cast<uint8_t>(source + (background * inverseAlpha + 127u) / 255u);
        }

        // 不透明なフォーマットへ出す前に背景色と合成する (docs/decisions.md D-019)。
        Imaging::SoftwareBitmap CompositeOnBackground(Imaging::SoftwareBitmap const& source,
                                                      uint32_t const backgroundArgb)
        {
            Imaging::SoftwareBitmap const bitmap =
                source.IsReadOnly() ? Imaging::SoftwareBitmap::Copy(source) : source;

            auto const backgroundRed   = static_cast<uint8_t>((backgroundArgb >> 16) & 0xFFu);
            auto const backgroundGreen = static_cast<uint8_t>((backgroundArgb >> 8) & 0xFFu);
            auto const backgroundBlue  = static_cast<uint8_t>(backgroundArgb & 0xFFu);

            Imaging::BitmapBuffer const buffer = bitmap.LockBuffer(Imaging::BitmapBufferAccessMode::Write);
            winrt::Windows::Foundation::IMemoryBufferReference const reference = buffer.CreateReference();

            uint8_t* const data = BufferBytes(reference);
            Imaging::BitmapPlaneDescription const plane = buffer.GetPlaneDescription(0);

            for (int32_t y = 0; y < plane.Height; ++y)
            {
                for (int32_t x = 0; x < plane.Width; ++x)
                {
                    uint8_t* const pixel = data + plane.StartIndex + y * plane.Stride + x * 4;
                    uint32_t const inverseAlpha = 255u - pixel[3];

                    pixel[0] = Blend(pixel[0], backgroundBlue, inverseAlpha);
                    pixel[1] = Blend(pixel[1], backgroundGreen, inverseAlpha);
                    pixel[2] = Blend(pixel[2], backgroundRed, inverseAlpha);
                    pixel[3] = 255;
                }
            }

            reference.Close();
            buffer.Close();
            return bitmap;
        }

        Storage::StorageFile CreateTempFile(std::filesystem::path const& outputPath)
        {
            Storage::StorageFolder const folder =
                Storage::StorageFolder::GetFolderFromPathAsync(
                    winrt::hstring{ outputPath.parent_path().wstring() }).get();

            std::wstring const name = outputPath.filename().wstring() + std::wstring{ kTempSuffix };
            return folder.CreateFileAsync(winrt::hstring{ name },
                                          Storage::CreationCollisionOption::GenerateUniqueName).get();
        }

        void WritePixels(Storage::StorageFile const& file,
                         Imaging::SoftwareBitmap const& bitmap,
                         ConversionOptions const& options)
        {
            std::optional<winrt::guid> const encoderId = EncoderIdFor(options.TargetFormat);
            Storage::Streams::IRandomAccessStream const stream =
                file.OpenAsync(Storage::FileAccessMode::ReadWrite).get();

            Imaging::BitmapEncoder const encoder = Imaging::BitmapEncoder::CreateAsync(
                encoderId.value(), stream, EncoderProperties(options)).get();
            encoder.SetSoftwareBitmap(bitmap);
            encoder.FlushAsync().get();
            stream.Close();
        }

        // 書き終わってから最終名に移す。ここで初めて出力ファイルが姿を現す。
        void Publish(Storage::StorageFile const& tempFile,
                     std::filesystem::path const& outputPath,
                     bool const overwrite)
        {
            tempFile.RenameAsync(winrt::hstring{ outputPath.filename().wstring() },
                                 overwrite ? Storage::NameCollisionOption::ReplaceExisting
                                           : Storage::NameCollisionOption::FailIfExists).get();
        }

        void DiscardTempFile(Storage::StorageFile const& tempFile) noexcept
        {
            if (!tempFile)
            {
                return;
            }

            try
            {
                tempFile.DeleteAsync(Storage::StorageDeleteOption::PermanentDelete).get();
            }
            catch (winrt::hresult_error const&)
            {
                // 後始末の失敗までは呼び出し元に伝えない。元の失敗理由の方が重要。
            }
        }
    }

    ConversionResult Convert(std::wstring_view const inputPath,
                             std::wstring_view const outputPath,
                             bool const overwrite,
                             ConversionOptions const& options)
    {
        if (OptionsError const error = Validate(options); error != OptionsError::None)
        {
            // HRESULT 由来ではないため、分類は Validate の結果から与える。
            ConversionResult result = MakeFailure(inputPath, outputPath, E_INVALIDARG);
            result.Error = KindFor(error);
            return result;
        }

        std::filesystem::path const output{ outputPath };
        Storage::StorageFile tempFile{ nullptr };

        try
        {
            Imaging::SoftwareBitmap bitmap = DecodePixels(inputPath, options);
            if (!SupportsAlpha(options.TargetFormat))
            {
                bitmap = CompositeOnBackground(bitmap, options.AlphaBackground);
            }

            tempFile = CreateTempFile(output);
            WritePixels(tempFile, bitmap, options);
            Publish(tempFile, output, overwrite);
            return MakeSuccess(inputPath, outputPath);
        }
        catch (winrt::hresult_error const& error)
        {
            DiscardTempFile(tempFile);
            return MakeFailure(inputPath, outputPath, error.code());
        }
    }
}
