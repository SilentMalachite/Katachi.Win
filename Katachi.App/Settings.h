#pragma once

// 設定の永続化 (CLAUDE.md §4.7 / docs/decisions.md D-008)。
// 非パッケージでも動く Microsoft.Windows.Storage の LocalSettings だけを使う。

#include <winrt/base.h>

#include <cstdint>
#include <string_view>

namespace winrt::Katachi::App::Settings
{
    // 保存キー。ここ以外に文字列を散らさない。
    inline constexpr std::wstring_view OutputFolder = L"OutputFolder";
    // フォーマットは列挙の値ではなく既定拡張子で持つ。並びを変えても壊れない。
    inline constexpr std::wstring_view OutputFormatExtension = L"OutputFormatExtension";
    inline constexpr std::wstring_view JpegQuality = L"JpegQuality";
    inline constexpr std::wstring_view CollisionPolicy = L"CollisionPolicy";
    inline constexpr std::wstring_view NamingRule = L"NamingRule";
    inline constexpr std::wstring_view NamePrefix = L"NamePrefix";
    inline constexpr std::wstring_view WindowWidth = L"WindowWidth";
    inline constexpr std::wstring_view WindowHeight = L"WindowHeight";

    hstring ReadString(std::wstring_view key, hstring const& fallback);
    void WriteString(std::wstring_view key, hstring const& value);

    int32_t ReadInt32(std::wstring_view key, int32_t fallback);
    void WriteInt32(std::wstring_view key, int32_t value);

    double ReadDouble(std::wstring_view key, double fallback);
    void WriteDouble(std::wstring_view key, double value);
}
