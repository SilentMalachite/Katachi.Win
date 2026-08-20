#pragma once

// .resw から表示文字列を引く (CLAUDE.md §4.6)。
// UI に出る文言を C++ のリテラルで書かないための唯一の入口。

#include <ConversionOptions.h>
#include <ConversionResult.h>
#include <ImageFormat.h>

#include <winrt/base.h>

#include <initializer_list>
#include <string_view>

namespace winrt::Katachi::App
{
    // implementation 名前空間から Core を素直に書けるようにする。
    // ここで別名を張らないと winrt::Katachi::Core を探しに行ってしまう。
    namespace Core = ::Katachi::Core;
}

namespace winrt::Katachi::App::Localization
{
    // キーに対応する文字列。見つからなければ空を返す。
    hstring Text(std::wstring_view key);

    // Text() の結果の "{0}" "{1}" ... を values で順に置き換える。
    hstring Format(std::wstring_view key, std::initializer_list<hstring> values);

    hstring ErrorText(Core::ConversionErrorKind kind);
    hstring SkipText(Core::OutputSkipReason reason);
    hstring CollisionText(Core::CollisionPolicy policy);
    hstring NamingText(Core::NamingRule rule);

    // フォーマットの表示名。製品名や技術名であって訳す対象ではないので
    // .resw には置かない。
    hstring FormatName(Core::ImageFormat format);
}
