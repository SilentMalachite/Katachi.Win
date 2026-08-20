#pragma once

// Katachi.Core は XAML に依存しない。Microsoft.UI.Xaml.* を
// ここに追加してはならない(CLAUDE.md §3 の依存方向)。

#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
