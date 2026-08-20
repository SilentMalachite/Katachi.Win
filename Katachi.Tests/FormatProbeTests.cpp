#include "third_party/catch2/catch_amalgamated.hpp"

#include <FormatProbe.h>

#include <algorithm>
#include <vector>

using Katachi::Core::CodecSupport;
using Katachi::Core::CodecSupportTable;
using Katachi::Core::ImageFormat;
using Katachi::Core::InputCandidates;
using Katachi::Core::OutputCandidates;
using Katachi::Core::ProbeInstalledCodecs;
using Katachi::Core::SupportFor;

namespace
{
    bool Contains(std::vector<ImageFormat> const& formats, ImageFormat format)
    {
        return std::find(formats.begin(), formats.end(), format) != formats.end();
    }
}

// --- 純関数としての絞り込み (実機のコーデック構成に依存しない) ---

TEST_CASE("出力候補はエンコード可能なものだけを表の順で返す", "[FormatProbe]")
{
    CodecSupportTable const table{
        { ImageFormat::Png,    true,  true  },
        { ImageFormat::WebP,   true,  false },
        { ImageFormat::Jpeg,   true,  true  },
        { ImageFormat::Avif,   true,  false },
    };

    CHECK(OutputCandidates(table) == std::vector{ ImageFormat::Png, ImageFormat::Jpeg });
}

TEST_CASE("入力候補はデコード可能なものだけを表の順で返す", "[FormatProbe]")
{
    CodecSupportTable const table{
        { ImageFormat::Png,  true,  true  },
        { ImageFormat::Heif, false, false },
        { ImageFormat::WebP, true,  false },
    };

    CHECK(InputCandidates(table) == std::vector{ ImageFormat::Png, ImageFormat::WebP });
}

TEST_CASE("Unknown のエントリはどちらの候補にも現れない", "[FormatProbe]")
{
    CodecSupportTable const table{
        { ImageFormat::Unknown, true, true },
        { ImageFormat::Png,     true, true },
    };

    CHECK(OutputCandidates(table) == std::vector{ ImageFormat::Png });
    CHECK(InputCandidates(table) == std::vector{ ImageFormat::Png });
}

TEST_CASE("表にないフォーマットの対応状況は不可として返る", "[FormatProbe]")
{
    CodecSupportTable const table{ { ImageFormat::Png, true, true } };

    CodecSupport const heif = SupportFor(table, ImageFormat::Heif);
    CHECK_FALSE(heif.CanDecode);
    CHECK_FALSE(heif.CanEncode);

    CodecSupport const png = SupportFor(table, ImageFormat::Png);
    CHECK(png.CanDecode);
    CHECK(png.CanEncode);
}

// --- 実機のコーデック構成に対する問い合わせ ---

TEST_CASE("実機の表は既知フォーマットを固定の順で列挙する", "[FormatProbe][machine]")
{
    CodecSupportTable const table = ProbeInstalledCodecs();

    std::vector<ImageFormat> formats;
    for (CodecSupport const& entry : table)
    {
        formats.push_back(entry.Format);
    }

    CHECK(formats == std::vector{
        ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::Bmp, ImageFormat::Gif,
        ImageFormat::Tiff, ImageFormat::JpegXr, ImageFormat::Heif,
        ImageFormat::WebP, ImageFormat::Avif });
}

TEST_CASE("WIC にエンコーダのないフォーマットは出力候補に現れない", "[FormatProbe][machine]")
{
    std::vector<ImageFormat> const candidates = OutputCandidates(ProbeInstalledCodecs());

    CHECK_FALSE(Contains(candidates, ImageFormat::WebP));
    CHECK_FALSE(Contains(candidates, ImageFormat::Avif));
}

TEST_CASE("標準コーデックは入出力ともに利用できる", "[FormatProbe][machine]")
{
    CodecSupportTable const table = ProbeInstalledCodecs();

    for (ImageFormat const format : { ImageFormat::Png, ImageFormat::Jpeg, ImageFormat::Bmp,
                                      ImageFormat::Gif, ImageFormat::Tiff, ImageFormat::JpegXr })
    {
        CAPTURE(static_cast<int>(format));
        CHECK(SupportFor(table, format).CanDecode);
        CHECK(SupportFor(table, format).CanEncode);
    }
}
