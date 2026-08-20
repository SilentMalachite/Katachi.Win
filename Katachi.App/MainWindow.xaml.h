#pragma once

#include "MainWindow.g.h"

#include "ViewModels/MainViewModel.h"

namespace winrt::Katachi::App::implementation
{
    struct MainWindow : MainWindowT<MainWindow>
    {
        MainWindow();

        Katachi::App::MainViewModel ViewModel() const { return m_viewModel; }

        fire_and_forget OnAddFilesClick(Windows::Foundation::IInspectable const& sender,
                                        Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnRemoveSelectedClick(Windows::Foundation::IInspectable const& sender,
                                   Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnClearFilesClick(Windows::Foundation::IInspectable const& sender,
                               Microsoft::UI::Xaml::RoutedEventArgs const& args);
        fire_and_forget OnBrowseFolderClick(Windows::Foundation::IInspectable const& sender,
                                            Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnConvertClick(Windows::Foundation::IInspectable const& sender,
                            Microsoft::UI::Xaml::RoutedEventArgs const& args);
        void OnCancelClick(Windows::Foundation::IInspectable const& sender,
                           Microsoft::UI::Xaml::RoutedEventArgs const& args);

        void OnDragOver(Windows::Foundation::IInspectable const& sender,
                        Microsoft::UI::Xaml::DragEventArgs const& args);
        fire_and_forget OnDrop(Windows::Foundation::IInspectable const& sender,
                               Microsoft::UI::Xaml::DragEventArgs const& args);

    private:
        void RestoreWindowSize();
        void SaveWindowSize();
        void DisableAnimationsIfRequested();

        Katachi::App::MainViewModel m_viewModel{ nullptr };
        winrt::event_token m_closedToken{};
    };
}

namespace winrt::Katachi::App::factory_implementation
{
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow>
    {
    };
}
