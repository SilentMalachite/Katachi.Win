#include <winrt/base.h>

#include "third_party/catch2/catch_amalgamated.hpp"

// CLAUDE.md §5: テストの main では MTA で apartment を初期化する。
// Core の非同期処理を .get() で待てるようにするため、UI スレッド(STA)を
// 模してはならない。
int wmain(int argc, wchar_t* argv[])
{
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    const int result = Catch::Session().run(argc, argv);
    winrt::uninit_apartment();
    return result;
}

TEST_CASE("テストハーネスが動作する", "[smoke]")
{
    REQUIRE(winrt::hstring{ L"katachi" } == L"katachi");
}
