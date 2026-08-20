#include "pch.h"

#include "Settings.h"

#include <winrt/Microsoft.Windows.Storage.h>

namespace winrt::Katachi::App::Settings
{
    namespace
    {
        // 非パッケージ構成では GetDefault() が使えない (D-003 / D-028)。
        // %LOCALAPPDATA%\<publisher>\<product>\ に置く GetForUnpackaged を使う。
        constexpr std::wstring_view kPublisher = L"SilentMalachite";
        constexpr std::wstring_view kProduct = L"Katachi";

        Windows::Foundation::Collections::IPropertySet Values()
        {
            return Microsoft::Windows::Storage::ApplicationData::GetForUnpackaged(
                hstring{ kPublisher }, hstring{ kProduct }).LocalSettings().Values();
        }

        // 保存されていないキーと、型の合わない値は既定値に倒す。
        template <typename T>
        T Read(std::wstring_view const key, T const& fallback)
        {
            Windows::Foundation::IInspectable const stored = Values().TryLookup(hstring{ key });
            if (!stored)
            {
                return fallback;
            }

            Windows::Foundation::IReference<T> const typed = stored.try_as<Windows::Foundation::IReference<T>>();
            return typed ? typed.Value() : fallback;
        }
    }

    hstring ReadString(std::wstring_view const key, hstring const& fallback)
    {
        Windows::Foundation::IInspectable const stored = Values().TryLookup(hstring{ key });
        if (!stored)
        {
            return fallback;
        }

        Windows::Foundation::IReference<hstring> const typed = stored.try_as<Windows::Foundation::IReference<hstring>>();
        return typed ? typed.Value() : fallback;
    }

    void WriteString(std::wstring_view const key, hstring const& value)
    {
        Values().Insert(hstring{ key }, box_value(value));
    }

    int32_t ReadInt32(std::wstring_view const key, int32_t const fallback)
    {
        return Read<int32_t>(key, fallback);
    }

    void WriteInt32(std::wstring_view const key, int32_t const value)
    {
        Values().Insert(hstring{ key }, box_value(value));
    }

    double ReadDouble(std::wstring_view const key, double const fallback)
    {
        return Read<double>(key, fallback);
    }

    void WriteDouble(std::wstring_view const key, double const value)
    {
        Values().Insert(hstring{ key }, box_value(value));
    }
}
