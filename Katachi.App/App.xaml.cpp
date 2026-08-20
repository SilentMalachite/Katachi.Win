#include "pch.h"

#include "App.xaml.h"
#include "MainWindow.xaml.h"

#include <string>

using namespace winrt;
using namespace Microsoft::UI::Xaml;

namespace winrt::Katachi::App::implementation
{
    App::App()
    {
        // HRESULT の生値はユーザーに見せないが、ログには残す (CLAUDE.md §4.6)。
        UnhandledException([](IInspectable const&, UnhandledExceptionEventArgs const& e)
        {
            OutputDebugStringW((std::wstring{ L"[Katachi] " } + std::wstring{ e.Message() } + L"\n").c_str());
        });
    }

    void App::OnLaunched(LaunchActivatedEventArgs const&)
    {
        m_window = make<Katachi::App::implementation::MainWindow>();
        m_window.Activate();
    }
}
