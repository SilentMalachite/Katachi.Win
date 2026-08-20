#pragma once

#include "FileEntry.g.h"

#include "Localization.h"

namespace winrt::Katachi::App::implementation
{
    struct FileEntry : FileEntryT<FileEntry>
    {
        explicit FileEntry(hstring const& fullPath);

        hstring FileName() const { return m_fileName; }
        hstring FolderPath() const { return m_folderPath; }
        hstring FullPath() const { return m_fullPath; }

        hstring StatusGlyph() const { return m_statusGlyph; }
        hstring StatusText() const { return m_statusText; }
        hstring Detail() const { return m_detail; }

        // 以下は XAML からは見えない。MainViewModel だけが呼ぶ。
        void MarkPending();
        void MarkConverting();
        void Apply(Core::ConversionResult const& result);

        winrt::event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(winrt::event_token const& token) noexcept;

    private:
        void Raise(hstring const& name);
        void SetStatus(hstring const& glyph, hstring const& text, hstring const& detail);

        hstring m_fullPath;
        hstring m_fileName;
        hstring m_folderPath;
        hstring m_statusGlyph;
        hstring m_statusText;
        hstring m_detail;

        winrt::event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}
