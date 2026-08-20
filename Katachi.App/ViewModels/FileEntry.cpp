#include "pch.h"

#include "FileEntry.h"
#if __has_include("FileEntry.g.cpp")
#include "FileEntry.g.cpp"
#endif

#include <filesystem>

using namespace winrt::Microsoft::UI::Xaml::Data;

namespace winrt::Katachi::App::implementation
{
    namespace
    {
        // Segoe Fluent Icons の字形。色に頼らずに状態を示す (CLAUDE.md §4.8)。
        constexpr std::wstring_view kGlyphPending = L"\uE712";
        constexpr std::wstring_view kGlyphConverting = L"\uE895";
        constexpr std::wstring_view kGlyphSucceeded = L"\uE73E";
        constexpr std::wstring_view kGlyphSkipped = L"\uE7BA";
        constexpr std::wstring_view kGlyphFailed = L"\uE711";
    }

    FileEntry::FileEntry(hstring const& fullPath)
        : m_fullPath{ fullPath }
    {
        std::filesystem::path const path{ std::wstring_view{ fullPath } };
        m_fileName = hstring{ path.filename().wstring() };
        m_folderPath = hstring{ path.parent_path().wstring() };
        MarkPending();
    }

    void FileEntry::MarkPending()
    {
        SetStatus(hstring{ kGlyphPending }, Localization::Text(L"StatusPending"), {});
    }

    void FileEntry::MarkConverting()
    {
        SetStatus(hstring{ kGlyphConverting }, Localization::Text(L"StatusConverting"), {});
    }

    void FileEntry::Apply(Core::ConversionResult const& result)
    {
        switch (result.Status)
        {
        case Core::ConversionStatus::Succeeded:
            SetStatus(hstring{ kGlyphSucceeded },
                      Localization::Text(L"StatusSucceeded"),
                      hstring{ result.OutputPath });
            return;

        case Core::ConversionStatus::Skipped:
            SetStatus(hstring{ kGlyphSkipped },
                      Localization::Text(L"StatusSkipped"),
                      Localization::SkipText(result.SkipReason));
            return;

        case Core::ConversionStatus::Failed:
        default:
            SetStatus(hstring{ kGlyphFailed },
                      Localization::Text(L"StatusFailed"),
                      Localization::ErrorText(result.Error));
            return;
        }
    }

    void FileEntry::SetStatus(hstring const& glyph, hstring const& text, hstring const& detail)
    {
        m_statusGlyph = glyph;
        m_statusText = text;
        m_detail = detail;

        Raise(L"StatusGlyph");
        Raise(L"StatusText");
        Raise(L"Detail");
    }

    void FileEntry::Raise(hstring const& name)
    {
        m_propertyChanged(*this, PropertyChangedEventArgs{ name });
    }

    winrt::event_token FileEntry::PropertyChanged(PropertyChangedEventHandler const& handler)
    {
        return m_propertyChanged.add(handler);
    }

    void FileEntry::PropertyChanged(winrt::event_token const& token) noexcept
    {
        m_propertyChanged.remove(token);
    }
}
