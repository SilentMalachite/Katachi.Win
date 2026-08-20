#include "pch.h"

#include "FormatProbe.h"

#include <algorithm>

namespace Katachi::Core
{
    namespace
    {
        namespace Imaging = winrt::Windows::Graphics::Imaging;

        // ImageFormat の宣言順。UI の候補もこの順で並ぶ。
        constexpr ImageFormat kProbedFormats[]{
            ImageFormat::Png,  ImageFormat::Jpeg,   ImageFormat::Bmp,
            ImageFormat::Gif,  ImageFormat::Tiff,   ImageFormat::JpegXr,
            ImageFormat::Heif, ImageFormat::WebP,   ImageFormat::Avif,
        };

        CodecSupport* Find(CodecSupportTable& table, ImageFormat format) noexcept
        {
            auto const it = std::find_if(table.begin(), table.end(),
                [format](CodecSupport const& entry) { return entry.Format == format; });
            return it == table.end() ? nullptr : &*it;
        }

        // デコーダは拡張子で照合する。AVIF には専用の DecoderId が無く
        // (ImageFormat.cpp 参照)、OS 拡張機能の有無をこの方法でしか見分けられないため。
        void MarkDecoders(CodecSupportTable& table)
        {
            for (Imaging::BitmapCodecInformation const& info : Imaging::BitmapDecoder::GetDecoderInformationEnumerator())
            {
                for (winrt::hstring const& extension : info.FileExtensions())
                {
                    if (CodecSupport* const entry = Find(table, FormatFromExtension(extension)))
                    {
                        entry->CanDecode = true;
                    }
                }
            }
        }

        // エンコーダは CodecId で照合する。EncoderIdFor を持たない WebP / AVIF は
        // ここで必ず外れるため、出力候補に紛れ込む余地が無い (CLAUDE.md §4.1)。
        void MarkEncoders(CodecSupportTable& table)
        {
            for (Imaging::BitmapCodecInformation const& info : Imaging::BitmapEncoder::GetEncoderInformationEnumerator())
            {
                if (CodecSupport* const entry = Find(table, FormatFromEncoderId(info.CodecId())))
                {
                    entry->CanEncode = true;
                }
            }
        }

        std::vector<ImageFormat> Filter(CodecSupportTable const& table,
                                        bool CodecSupport::* member)
        {
            std::vector<ImageFormat> candidates;
            for (CodecSupport const& entry : table)
            {
                if (entry.Format != ImageFormat::Unknown && entry.*member)
                {
                    candidates.push_back(entry.Format);
                }
            }
            return candidates;
        }
    }

    CodecSupportTable ProbeInstalledCodecs()
    {
        CodecSupportTable table;
        table.reserve(std::size(kProbedFormats));
        for (ImageFormat const format : kProbedFormats)
        {
            table.push_back(CodecSupport{ format, false, false });
        }

        MarkDecoders(table);
        MarkEncoders(table);
        return table;
    }

    CodecSupport SupportFor(CodecSupportTable const& table, ImageFormat format) noexcept
    {
        auto const it = std::find_if(table.begin(), table.end(),
            [format](CodecSupport const& entry) { return entry.Format == format; });
        return it == table.end() ? CodecSupport{ format, false, false } : *it;
    }

    std::vector<ImageFormat> InputCandidates(CodecSupportTable const& table)
    {
        return Filter(table, &CodecSupport::CanDecode);
    }

    std::vector<ImageFormat> OutputCandidates(CodecSupportTable const& table)
    {
        return Filter(table, &CodecSupport::CanEncode);
    }
}
