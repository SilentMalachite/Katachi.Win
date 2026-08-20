#pragma once

#include "MainViewModel.g.h"

#include "FileEntry.h"

#include <BatchConverter.h>
#include <FormatProbe.h>

#include <vector>

namespace winrt::Katachi::App::implementation
{
    struct MainViewModel : MainViewModelT<MainViewModel>
    {
        MainViewModel();

        Windows::Foundation::Collections::IObservableVector<Katachi::App::FileEntry> Files() const { return m_files; }
        Windows::Foundation::Collections::IVector<Windows::Foundation::IInspectable> OutputFormats() const { return m_formatNames; }
        Windows::Foundation::Collections::IVector<Windows::Foundation::IInspectable> CollisionPolicies() const { return m_collisionNames; }
        Windows::Foundation::Collections::IVector<Windows::Foundation::IInspectable> NamingRules() const { return m_namingNames; }
        Windows::Foundation::Collections::IVector<hstring> InputExtensions() const { return m_inputExtensions; }

        int32_t SelectedFormatIndex() const { return m_formatIndex; }
        void SelectedFormatIndex(int32_t value);

        int32_t SelectedCollisionIndex() const { return m_collisionIndex; }
        void SelectedCollisionIndex(int32_t value);

        int32_t SelectedNamingIndex() const { return m_namingIndex; }
        void SelectedNamingIndex(int32_t value);

        hstring NamePrefix() const { return m_namePrefix; }
        void NamePrefix(hstring const& value);

        bool IsPrefixEnabled() const;

        double Quality() const { return m_quality; }
        void Quality(double value);

        bool IsQualityEnabled() const;

        double ResizeWidth() const { return m_resizeWidth; }
        void ResizeWidth(double value);

        double ResizeHeight() const { return m_resizeHeight; }
        void ResizeHeight(double value);

        bool MaintainAspectRatio() const { return m_maintainAspect; }
        void MaintainAspectRatio(bool value);

        hstring OutputFolder() const { return m_outputFolder; }
        hstring OutputFolderDisplay() const;

        bool IsBusy() const { return m_isBusy; }
        bool IsIdle() const { return !m_isBusy; }
        bool HasFiles() const { return m_files.Size() != 0; }

        double ProgressValue() const { return m_progressValue; }
        double ProgressMaximum() const { return m_progressMaximum; }
        hstring ProgressText() const { return m_progressText; }
        hstring StatusMessage() const { return m_statusMessage; }
        bool HasStatusMessage() const { return !m_statusMessage.empty(); }

        void AddPaths(Windows::Foundation::Collections::IVectorView<hstring> const& paths);
        void RemoveEntries(Windows::Foundation::Collections::IVectorView<Windows::Foundation::IInspectable> const& entries);
        void ClearFiles();
        void SetOutputFolder(hstring const& path);

        void StartConversion();
        void Cancel();
        void SaveSettings();

        winrt::event_token PropertyChanged(Microsoft::UI::Xaml::Data::PropertyChangedEventHandler const& handler);
        void PropertyChanged(winrt::event_token const& token) noexcept;

    private:
        void Raise(hstring const& name);
        void SetBusy(bool value);
        void SetStatusMessage(hstring const& message);
        void UpdateProgressText();

        void LoadSettings();
        void AddOneFile(std::wstring const& path);
        bool IsSupportedInput(std::wstring const& path) const;
        Core::ImageFormat SelectedFormat() const;
        Core::NamingRule SelectedNaming() const;
        Core::ConversionOptions BuildOptions() const;

        // 変換スレッドから DispatcherQueue 経由で呼ばれる。
        void OnProgress(Core::BatchProgress const& progress);
        void OnFinished(Windows::Foundation::AsyncStatus status);

        Microsoft::UI::Dispatching::DispatcherQueue m_queue{ nullptr };

        Core::CodecSupportTable m_codecs;
        std::vector<Core::ImageFormat> m_outputFormats;

        Windows::Foundation::Collections::IObservableVector<Katachi::App::FileEntry> m_files;
        Windows::Foundation::Collections::IVector<Windows::Foundation::IInspectable> m_formatNames;
        Windows::Foundation::Collections::IVector<Windows::Foundation::IInspectable> m_collisionNames;
        Windows::Foundation::Collections::IVector<Windows::Foundation::IInspectable> m_namingNames;
        Windows::Foundation::Collections::IVector<hstring> m_inputExtensions;

        int32_t m_formatIndex = -1;
        int32_t m_collisionIndex = 1;  // 既定は Rename (CLAUDE.md §4.4)
        int32_t m_namingIndex = 0;     // 既定は元の名前を維持 (docs/decisions.md D-032)
        hstring m_namePrefix;
        double m_quality = 90.0;
        double m_resizeWidth = std::numeric_limits<double>::quiet_NaN();
        double m_resizeHeight = std::numeric_limits<double>::quiet_NaN();
        bool m_maintainAspect = true;

        hstring m_outputFolder;
        hstring m_statusMessage;
        hstring m_progressText;
        double m_progressValue = 0.0;
        double m_progressMaximum = 1.0;
        bool m_isBusy = false;

        uint32_t m_succeeded = 0;
        uint32_t m_skipped = 0;
        uint32_t m_failed = 0;

        Windows::Foundation::IAsyncAction m_operation{ nullptr };

        winrt::event<Microsoft::UI::Xaml::Data::PropertyChangedEventHandler> m_propertyChanged;
    };
}

namespace winrt::Katachi::App::factory_implementation
{
    struct MainViewModel : MainViewModelT<MainViewModel, implementation::MainViewModel>
    {
    };
}
