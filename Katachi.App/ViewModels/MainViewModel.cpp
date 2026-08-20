#include "pch.h"

#include "MainViewModel.h"
#if __has_include("MainViewModel.g.cpp")
#include "MainViewModel.g.cpp"
#endif

#include "Settings.h"

#include <algorithm>
#include <filesystem>
#include <memory>

using namespace winrt::Microsoft::UI::Xaml::Data;
using winrt::Windows::Foundation::AsyncStatus;
using winrt::Windows::Foundation::IAsyncAction;
using winrt::Windows::Foundation::IInspectable;

namespace winrt::Katachi::App::implementation
{
    namespace
    {
        constexpr Core::CollisionPolicy kCollisionOrder[]{
            Core::CollisionPolicy::Overwrite,
            Core::CollisionPolicy::Rename,
            Core::CollisionPolicy::Skip,
        };

        constexpr Core::NamingRule kNamingOrder[]{
            Core::NamingRule::KeepOriginalName,
            Core::NamingRule::Sequential,
        };

        bool SameFile(std::wstring_view const left, std::wstring_view const right) noexcept
        {
            return ::CompareStringOrdinal(left.data(), static_cast<int>(left.size()),
                                          right.data(), static_cast<int>(right.size()),
                                          TRUE) == CSTR_EQUAL;
        }

        // NumberBox の空欄は NaN で入る。0 以下は Core が弾くのでここでは触らない。
        std::optional<int32_t> ToDimension(double const value) noexcept
        {
            if (std::isnan(value))
            {
                return std::nullopt;
            }
            return static_cast<int32_t>(value);
        }
    }

    MainViewModel::MainViewModel()
        : m_queue{ Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread() }
        , m_codecs{ Core::ProbeInstalledCodecs() }
        , m_files{ single_threaded_observable_vector<Katachi::App::FileEntry>() }
        , m_formatNames{ single_threaded_vector<IInspectable>() }
        , m_collisionNames{ single_threaded_vector<IInspectable>() }
        , m_namingNames{ single_threaded_vector<IInspectable>() }
        , m_inputExtensions{ single_threaded_vector<hstring>() }
    {
        // 出力候補は実機で使えるものだけ。WebP はここに現れない (CLAUDE.md §4.1)。
        m_outputFormats = Core::OutputCandidates(m_codecs);
        for (Core::ImageFormat const format : m_outputFormats)
        {
            m_formatNames.Append(box_value(Localization::FormatName(format)));
        }

        for (Core::CollisionPolicy const policy : kCollisionOrder)
        {
            m_collisionNames.Append(box_value(Localization::CollisionText(policy)));
        }

        for (Core::NamingRule const rule : kNamingOrder)
        {
            m_namingNames.Append(box_value(Localization::NamingText(rule)));
        }

        for (Core::ImageFormat const format : Core::InputCandidates(m_codecs))
        {
            for (std::wstring const& extension : Core::KnownExtensions(format))
            {
                m_inputExtensions.Append(hstring{ extension });
            }
        }

        LoadSettings();
        UpdateProgressText();
    }

    void MainViewModel::LoadSettings()
    {
        m_outputFolder = Settings::ReadString(Settings::OutputFolder, {});

        hstring const extension = Settings::ReadString(Settings::OutputFormatExtension, {});
        Core::ImageFormat const stored = Core::FormatFromExtension(extension);
        auto const found = std::find(m_outputFormats.begin(), m_outputFormats.end(), stored);
        m_formatIndex = found != m_outputFormats.end()
            ? static_cast<int32_t>(std::distance(m_outputFormats.begin(), found))
            : (m_outputFormats.empty() ? -1 : 0);

        m_quality = std::clamp(Settings::ReadDouble(Settings::JpegQuality, 90.0), 1.0, 100.0);
        m_collisionIndex = std::clamp(Settings::ReadInt32(Settings::CollisionPolicy, 1), 0,
                                      static_cast<int32_t>(std::size(kCollisionOrder)) - 1);
        m_namingIndex = std::clamp(Settings::ReadInt32(Settings::NamingRule, 0), 0,
                                   static_cast<int32_t>(std::size(kNamingOrder)) - 1);
        m_namePrefix = Settings::ReadString(Settings::NamePrefix, {});
    }

    void MainViewModel::SaveSettings()
    {
        Settings::WriteString(Settings::OutputFolder, m_outputFolder);
        Settings::WriteString(Settings::OutputFormatExtension,
                              hstring{ Core::DefaultExtension(SelectedFormat()) });
        Settings::WriteDouble(Settings::JpegQuality, m_quality);
        Settings::WriteInt32(Settings::CollisionPolicy, m_collisionIndex);
        Settings::WriteInt32(Settings::NamingRule, m_namingIndex);
        Settings::WriteString(Settings::NamePrefix, m_namePrefix);
    }

    Core::ImageFormat MainViewModel::SelectedFormat() const
    {
        if (m_formatIndex < 0 || static_cast<size_t>(m_formatIndex) >= m_outputFormats.size())
        {
            return Core::ImageFormat::Unknown;
        }
        return m_outputFormats[static_cast<size_t>(m_formatIndex)];
    }

    Core::NamingRule MainViewModel::SelectedNaming() const
    {
        if (m_namingIndex < 0 || static_cast<size_t>(m_namingIndex) >= std::size(kNamingOrder))
        {
            return Core::NamingRule::KeepOriginalName;
        }
        return kNamingOrder[static_cast<size_t>(m_namingIndex)];
    }

    bool MainViewModel::IsQualityEnabled() const
    {
        Core::ImageFormat const format = SelectedFormat();
        return format == Core::ImageFormat::Jpeg
            || format == Core::ImageFormat::JpegXr
            || format == Core::ImageFormat::Heif;
    }

    hstring MainViewModel::OutputFolderDisplay() const
    {
        return m_outputFolder.empty() ? Localization::Text(L"MessageNoOutputFolder") : m_outputFolder;
    }

    void MainViewModel::SelectedFormatIndex(int32_t const value)
    {
        if (m_formatIndex == value)
        {
            return;
        }
        m_formatIndex = value;
        Raise(L"SelectedFormatIndex");
        Raise(L"IsQualityEnabled");
    }

    void MainViewModel::SelectedCollisionIndex(int32_t const value)
    {
        if (m_collisionIndex == value)
        {
            return;
        }
        m_collisionIndex = value;
        Raise(L"SelectedCollisionIndex");
    }

    void MainViewModel::SelectedNamingIndex(int32_t const value)
    {
        if (m_namingIndex == value)
        {
            return;
        }
        m_namingIndex = value;
        Raise(L"SelectedNamingIndex");
        Raise(L"IsPrefixEnabled");
    }

    void MainViewModel::NamePrefix(hstring const& value)
    {
        if (m_namePrefix == value)
        {
            return;
        }
        m_namePrefix = value;
        Raise(L"NamePrefix");
    }

    bool MainViewModel::IsPrefixEnabled() const
    {
        return !m_isBusy && SelectedNaming() == Core::NamingRule::Sequential;
    }

    void MainViewModel::Quality(double const value)
    {
        if (m_quality == value)
        {
            return;
        }
        m_quality = value;
        Raise(L"Quality");
    }

    void MainViewModel::ResizeWidth(double const value)
    {
        m_resizeWidth = value;
        Raise(L"ResizeWidth");
    }

    void MainViewModel::ResizeHeight(double const value)
    {
        m_resizeHeight = value;
        Raise(L"ResizeHeight");
    }

    void MainViewModel::MaintainAspectRatio(bool const value)
    {
        if (m_maintainAspect == value)
        {
            return;
        }
        m_maintainAspect = value;
        Raise(L"MaintainAspectRatio");
    }

    void MainViewModel::SetOutputFolder(hstring const& path)
    {
        m_outputFolder = path;
        Raise(L"OutputFolder");
        Raise(L"OutputFolderDisplay");
        SetStatusMessage({});
    }

    bool MainViewModel::IsSupportedInput(std::wstring const& path) const
    {
        std::filesystem::path const file{ path };
        Core::ImageFormat const format = Core::FormatFromExtension(file.extension().wstring());
        return Core::SupportFor(m_codecs, format).CanDecode;
    }

    void MainViewModel::AddOneFile(std::wstring const& path)
    {
        if (!IsSupportedInput(path))
        {
            return;
        }

        for (Katachi::App::FileEntry const& existing : m_files)
        {
            if (SameFile(existing.FullPath(), path))
            {
                return;
            }
        }

        m_files.Append(make<FileEntry>(hstring{ path }));
    }

    void MainViewModel::AddPaths(Windows::Foundation::Collections::IVectorView<hstring> const& paths)
    {
        std::error_code error;

        for (hstring const& path : paths)
        {
            std::filesystem::path const entry{ std::wstring_view{ path } };

            if (!std::filesystem::is_directory(entry, error))
            {
                AddOneFile(entry.wstring());
                continue;
            }

            // §4.5: フォルダは直下だけを見る。再帰しない。
            std::filesystem::directory_iterator iterator{ entry, error };
            if (error)
            {
                continue;
            }

            for (std::filesystem::directory_entry const& child : iterator)
            {
                if (child.is_regular_file(error))
                {
                    AddOneFile(child.path().wstring());
                }
            }
        }

        Raise(L"HasFiles");
        UpdateProgressText();
        SetStatusMessage({});
    }

    void MainViewModel::RemoveEntries(
        Windows::Foundation::Collections::IVectorView<IInspectable> const& entries)
    {
        for (IInspectable const& item : entries)
        {
            Katachi::App::FileEntry const entry = item.try_as<Katachi::App::FileEntry>();
            if (!entry)
            {
                continue;
            }

            uint32_t index = 0;
            if (m_files.IndexOf(entry, index))
            {
                m_files.RemoveAt(index);
            }
        }

        Raise(L"HasFiles");
        UpdateProgressText();
    }

    void MainViewModel::ClearFiles()
    {
        m_files.Clear();
        m_progressValue = 0.0;
        Raise(L"ProgressValue");
        Raise(L"HasFiles");
        UpdateProgressText();
        SetStatusMessage({});
    }

    Core::ConversionOptions MainViewModel::BuildOptions() const
    {
        Core::ConversionOptions options;
        options.TargetFormat = SelectedFormat();
        options.JpegQuality = static_cast<float>(m_quality / 100.0);
        options.Resize.Width = ToDimension(m_resizeWidth);
        options.Resize.Height = ToDimension(m_resizeHeight);
        options.Resize.MaintainAspectRatio = m_maintainAspect;
        options.Collision = kCollisionOrder[static_cast<size_t>(m_collisionIndex)];
        options.Naming.Rule = SelectedNaming();
        options.Naming.Prefix = m_namePrefix;
        return options;
    }

    void MainViewModel::StartConversion()
    {
        if (m_isBusy)
        {
            return;
        }

        if (m_files.Size() == 0)
        {
            SetStatusMessage(Localization::Text(L"MessageNeedFiles"));
            return;
        }

        if (SelectedFormat() == Core::ImageFormat::Unknown)
        {
            SetStatusMessage(Localization::Text(L"MessageNeedFormat"));
            return;
        }

        if (m_outputFolder.empty())
        {
            SetStatusMessage(Localization::Text(L"MessageNeedOutputFolder"));
            return;
        }

        Core::ConversionOptions options = BuildOptions();

        // 全件が同じ理由で失敗する指定は、始める前に止めて理由を出す。
        if (Core::Validate(options) == Core::OptionsError::InvalidNamePrefix)
        {
            SetStatusMessage(Localization::Text(L"MessageInvalidPrefix"));
            return;
        }

        std::vector<std::wstring> inputs;
        inputs.reserve(m_files.Size());
        for (Katachi::App::FileEntry const& entry : m_files)
        {
            get_self<FileEntry>(entry)->MarkPending();
            inputs.emplace_back(entry.FullPath());
        }

        m_succeeded = 0;
        m_skipped = 0;
        m_failed = 0;
        m_progressValue = 0.0;
        m_progressMaximum = static_cast<double>(inputs.size());
        Raise(L"ProgressValue");
        Raise(L"ProgressMaximum");
        SetStatusMessage({});
        SetBusy(true);
        UpdateProgressText();

        auto const weak = get_weak();
        auto const queue = m_queue;

        m_operation = Core::ConvertBatchAsync(
            std::move(inputs), std::wstring{ m_outputFolder }, std::move(options),
            [weak, queue](Core::BatchProgress const& progress)
            {
                // バックグラウンドスレッドから来る。UI へは自分でマーシャリングする (D-009)。
                auto const carried = std::make_shared<Core::BatchProgress>(progress);
                queue.TryEnqueue([weak, carried]
                {
                    if (auto const self = weak.get())
                    {
                        self->OnProgress(*carried);
                    }
                });
            });

        m_operation.Completed([weak, queue](IAsyncAction const&, AsyncStatus const status)
        {
            queue.TryEnqueue([weak, status]
            {
                if (auto const self = weak.get())
                {
                    self->OnFinished(status);
                }
            });
        });
    }

    void MainViewModel::Cancel()
    {
        if (m_operation)
        {
            m_operation.Cancel();
        }
    }

    void MainViewModel::OnProgress(Core::BatchProgress const& progress)
    {
        uint32_t const index = progress.Completed - 1;
        if (index < m_files.Size())
        {
            get_self<FileEntry>(m_files.GetAt(index))->Apply(progress.Result);
        }

        switch (progress.Result.Status)
        {
        case Core::ConversionStatus::Succeeded: ++m_succeeded; break;
        case Core::ConversionStatus::Skipped:   ++m_skipped;   break;
        case Core::ConversionStatus::Failed:
        default:                                ++m_failed;    break;
        }

        m_progressValue = static_cast<double>(progress.Completed);
        Raise(L"ProgressValue");
        UpdateProgressText();
    }

    void MainViewModel::OnFinished(AsyncStatus const status)
    {
        m_operation = nullptr;
        SetBusy(false);

        hstring const counts[]{
            to_hstring(m_succeeded), to_hstring(m_skipped), to_hstring(m_failed)
        };

        SetStatusMessage(status == AsyncStatus::Canceled
            ? Localization::Format(L"MessageCancelledSummary", { counts[0], counts[1], counts[2] })
            : Localization::Format(L"MessageSummary", { counts[0], counts[1], counts[2] }));

        SaveSettings();
    }

    void MainViewModel::UpdateProgressText()
    {
        // 変換していない間は「これから何件やるか」を出す。
        uint32_t const total = m_isBusy
            ? static_cast<uint32_t>(m_progressMaximum)
            : m_files.Size();

        m_progressText = Localization::Format(L"MessageProgress",
            { to_hstring(static_cast<uint32_t>(m_progressValue)), to_hstring(total) });
        Raise(L"ProgressText");
    }

    void MainViewModel::SetBusy(bool const value)
    {
        if (m_isBusy == value)
        {
            return;
        }
        m_isBusy = value;
        Raise(L"IsBusy");
        Raise(L"IsIdle");
        Raise(L"IsPrefixEnabled");
    }

    void MainViewModel::SetStatusMessage(hstring const& message)
    {
        m_statusMessage = message;
        Raise(L"StatusMessage");
        Raise(L"HasStatusMessage");
    }

    void MainViewModel::Raise(hstring const& name)
    {
        m_propertyChanged(*this, PropertyChangedEventArgs{ name });
    }

    winrt::event_token MainViewModel::PropertyChanged(PropertyChangedEventHandler const& handler)
    {
        return m_propertyChanged.add(handler);
    }

    void MainViewModel::PropertyChanged(winrt::event_token const& token) noexcept
    {
        m_propertyChanged.remove(token);
    }
}
