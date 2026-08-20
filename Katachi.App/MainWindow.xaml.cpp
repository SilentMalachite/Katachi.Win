#include "pch.h"

#include "MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Localization.h"
#include "Settings.h"

#include <winrt/Microsoft.Windows.Storage.Pickers.h>
#include <winrt/Windows.ApplicationModel.DataTransfer.h>
#include <winrt/Windows.UI.ViewManagement.h>

#include <algorithm>
#include <vector>

using namespace winrt::Microsoft::UI::Xaml;
using winrt::Windows::ApplicationModel::DataTransfer::DataPackageOperation;
using winrt::Windows::ApplicationModel::DataTransfer::StandardDataFormats;
using winrt::Windows::Foundation::IInspectable;

namespace Pickers = winrt::Microsoft::Windows::Storage::Pickers;

namespace winrt::Katachi::App::implementation
{
    namespace
    {
        // 初回起動時の大きさ。設定に残っていればそちらを使う。
        constexpr int32_t kDefaultWidth = 1000;
        constexpr int32_t kDefaultHeight = 1010;
        constexpr int32_t kMinimumWidth = 640;
        constexpr int32_t kMinimumHeight = 480;

        Windows::Foundation::Collections::IVectorView<hstring> ToView(std::vector<hstring> paths)
        {
            return single_threaded_vector<hstring>(std::move(paths)).GetView();
        }
    }

    MainWindow::MainWindow()
    {
        // x:Bind は InitializeComponent の中で評価される。先に用意しておく。
        m_viewModel = make<MainViewModel>();

        InitializeComponent();

        Title(Localization::Text(L"AppTitle"));
        RestoreWindowSize();
        DisableAnimationsIfRequested();

        m_closedToken = Closed([this](IInspectable const&, WindowEventArgs const&)
        {
            SaveWindowSize();
            m_viewModel.SaveSettings();
        });
    }

    void MainWindow::RestoreWindowSize()
    {
        auto const width = static_cast<int32_t>(
            Settings::ReadDouble(Settings::WindowWidth, kDefaultWidth));
        auto const height = static_cast<int32_t>(
            Settings::ReadDouble(Settings::WindowHeight, kDefaultHeight));

        AppWindow().Resize({ std::max(width, kMinimumWidth), std::max(height, kMinimumHeight) });
    }

    void MainWindow::SaveWindowSize()
    {
        Windows::Graphics::SizeInt32 const size = AppWindow().Size();
        Settings::WriteDouble(Settings::WindowWidth, static_cast<double>(size.Width));
        Settings::WriteDouble(Settings::WindowHeight, static_cast<double>(size.Height));
    }

    void MainWindow::DisableAnimationsIfRequested()
    {
        // CLAUDE.md §4.8: システムがアニメーションを切っていれば従う。
        Windows::UI::ViewManagement::UISettings const settings;
        if (!settings.AnimationsEnabled())
        {
            FileList().ItemContainerTransitions(nullptr);
        }
    }

    fire_and_forget MainWindow::OnAddFilesClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto const lifetime = get_strong();

        try
        {
            Pickers::FileOpenPicker picker{ AppWindow().Id() };
            picker.SuggestedStartLocation(Pickers::PickerLocationId::PicturesLibrary);
            for (hstring const& extension : m_viewModel.InputExtensions())
            {
                picker.FileTypeFilter().Append(extension);
            }

            auto const picked = co_await picker.PickMultipleFilesAsync();
            if (!picked || picked.Size() == 0)
            {
                co_return;
            }

            std::vector<hstring> paths;
            paths.reserve(picked.Size());
            for (Pickers::PickFileResult const& file : picked)
            {
                paths.push_back(file.Path());
            }

            m_viewModel.AddPaths(ToView(std::move(paths)));
        }
        catch (hresult_error const&)
        {
            // ピッカーの失敗で落とさない。一覧はそのまま。
        }
    }

    fire_and_forget MainWindow::OnBrowseFolderClick(IInspectable const&, RoutedEventArgs const&)
    {
        auto const lifetime = get_strong();

        try
        {
            Pickers::FolderPicker picker{ AppWindow().Id() };
            picker.SuggestedStartLocation(Pickers::PickerLocationId::PicturesLibrary);

            auto const folder = co_await picker.PickSingleFolderAsync();
            if (folder)
            {
                m_viewModel.SetOutputFolder(folder.Path());
            }
        }
        catch (hresult_error const&)
        {
        }
    }

    void MainWindow::OnRemoveSelectedClick(IInspectable const&, RoutedEventArgs const&)
    {
        std::vector<IInspectable> selected;
        for (IInspectable const& item : FileList().SelectedItems())
        {
            selected.push_back(item);
        }

        m_viewModel.RemoveEntries(single_threaded_vector<IInspectable>(std::move(selected)).GetView());
    }

    void MainWindow::OnClearFilesClick(IInspectable const&, RoutedEventArgs const&)
    {
        m_viewModel.ClearFiles();
    }

    void MainWindow::OnConvertClick(IInspectable const&, RoutedEventArgs const&)
    {
        m_viewModel.StartConversion();
    }

    void MainWindow::OnCancelClick(IInspectable const&, RoutedEventArgs const&)
    {
        m_viewModel.Cancel();
    }

    void MainWindow::OnDragOver(IInspectable const&, DragEventArgs const& args)
    {
        bool const acceptable = !m_viewModel.IsBusy()
            && args.DataView().Contains(StandardDataFormats::StorageItems());

        args.AcceptedOperation(acceptable ? DataPackageOperation::Copy : DataPackageOperation::None);
    }

    fire_and_forget MainWindow::OnDrop(IInspectable const&, DragEventArgs const& args)
    {
        auto const lifetime = get_strong();
        auto const view = args.DataView();          // co_await を跨ぐので参照ではなく値で持つ。
        auto const deferral = args.GetDeferral();

        try
        {
            if (m_viewModel.IsBusy() || !view.Contains(StandardDataFormats::StorageItems()))
            {
                deferral.Complete();
                co_return;
            }

            auto const items = co_await view.GetStorageItemsAsync();

            std::vector<hstring> paths;
            paths.reserve(items.Size());
            for (Windows::Storage::IStorageItem const& item : items)
            {
                paths.push_back(item.Path());
            }

            m_viewModel.AddPaths(ToView(std::move(paths)));
        }
        catch (hresult_error const&)
        {
        }

        deferral.Complete();
    }
}
