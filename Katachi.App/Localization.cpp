#include "pch.h"

#include "Localization.h"

#include <winrt/Microsoft.Windows.ApplicationModel.Resources.h>

#include <string>

namespace winrt::Katachi::App::Localization
{
    namespace
    {
        using Microsoft::Windows::ApplicationModel::Resources::ResourceLoader;

        // 既定の構築で実行ファイル名に対応する .pri を開く。非パッケージでも同じ。
        ResourceLoader const& Loader()
        {
            static ResourceLoader const instance{};
            return instance;
        }

        std::wstring Placeholder(size_t const index)
        {
            return L"{" + std::to_wstring(index) + L"}";
        }
    }

    hstring Text(std::wstring_view const key)
    {
        return Loader().GetString(hstring{ key });
    }

    hstring Format(std::wstring_view const key, std::initializer_list<hstring> const values)
    {
        std::wstring text{ Text(key) };

        size_t index = 0;
        for (hstring const& value : values)
        {
            std::wstring const token = Placeholder(index++);
            for (size_t at = text.find(token); at != std::wstring::npos; at = text.find(token, at))
            {
                text.replace(at, token.size(), value);
                at += value.size();
            }
        }

        return hstring{ text };
    }

    hstring ErrorText(Core::ConversionErrorKind const kind)
    {
        switch (kind)
        {
        case Core::ConversionErrorKind::FileNotFound:      return Text(L"ErrorFileNotFound");
        case Core::ConversionErrorKind::AccessDenied:      return Text(L"ErrorAccessDenied");
        case Core::ConversionErrorKind::UnsupportedFormat: return Text(L"ErrorUnsupportedFormat");
        case Core::ConversionErrorKind::InvalidOptions:    return Text(L"ErrorInvalidOptions");
        case Core::ConversionErrorKind::CorruptedInput:    return Text(L"ErrorCorruptedInput");
        case Core::ConversionErrorKind::OutOfMemory:       return Text(L"ErrorOutOfMemory");
        case Core::ConversionErrorKind::DiskFull:          return Text(L"ErrorDiskFull");
        case Core::ConversionErrorKind::Cancelled:         return Text(L"ErrorCancelled");
        case Core::ConversionErrorKind::Unknown:           return Text(L"ErrorUnknown");
        case Core::ConversionErrorKind::None:
        default:                                           return {};
        }
    }

    hstring SkipText(Core::OutputSkipReason const reason)
    {
        switch (reason)
        {
        case Core::OutputSkipReason::SameAsInput:         return Text(L"SkipSameAsInput");
        case Core::OutputSkipReason::CollisionPolicySkip: return Text(L"SkipCollisionPolicySkip");
        case Core::OutputSkipReason::None:
        default:                                          return {};
        }
    }

    hstring CollisionText(Core::CollisionPolicy const policy)
    {
        switch (policy)
        {
        case Core::CollisionPolicy::Overwrite: return Text(L"CollisionOverwrite");
        case Core::CollisionPolicy::Skip:      return Text(L"CollisionSkip");
        case Core::CollisionPolicy::Rename:
        default:                               return Text(L"CollisionRename");
        }
    }

    hstring NamingText(Core::NamingRule const rule)
    {
        switch (rule)
        {
        case Core::NamingRule::Sequential:       return Text(L"NamingSequential");
        case Core::NamingRule::KeepOriginalName:
        default:                                 return Text(L"NamingKeepOriginal");
        }
    }

    hstring FormatName(Core::ImageFormat const format)
    {
        switch (format)
        {
        case Core::ImageFormat::Png:    return L"PNG";
        case Core::ImageFormat::Jpeg:   return L"JPEG";
        case Core::ImageFormat::Bmp:    return L"BMP";
        case Core::ImageFormat::Gif:    return L"GIF";
        case Core::ImageFormat::Tiff:   return L"TIFF";
        case Core::ImageFormat::JpegXr: return L"JPEG XR";
        case Core::ImageFormat::Heif:   return L"HEIF";
        case Core::ImageFormat::WebP:   return L"WebP";
        case Core::ImageFormat::Avif:   return L"AVIF";
        case Core::ImageFormat::Unknown:
        default:                        return {};
        }
    }
}
