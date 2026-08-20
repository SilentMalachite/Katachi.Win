#include "third_party/catch2/catch_amalgamated.hpp"

#include <OutputNamer.h>

#include <algorithm>
#include <initializer_list>
#include <string>
#include <vector>

using Katachi::Core::CollisionPolicy;
using Katachi::Core::ImageFormat;
using Katachi::Core::OutputDecision;
using Katachi::Core::OutputPlan;
using Katachi::Core::OutputSkipReason;
using Katachi::Core::PathExistsFn;
using Katachi::Core::PlanOutput;

namespace
{
    // 実ファイルを作らずに衝突を再現するための偽の存在判定
    PathExistsFn ExistsIn(std::initializer_list<wchar_t const*> paths)
    {
        std::vector<std::wstring> const known(paths.begin(), paths.end());
        return [known](std::wstring_view candidate) {
            return std::find(known.begin(), known.end(), candidate) != known.end();
        };
    }

    PathExistsFn const NothingExists = [](std::wstring_view) { return false; };
    PathExistsFn const EverythingExists = [](std::wstring_view) { return true; };
}

TEST_CASE("拡張子を付け替えて出力先フォルダに置く", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\photo.png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, NothingExists);

    CHECK(plan.Decision == OutputDecision::Write);
    CHECK(plan.Path == LR"(C:\out\photo.jpg)");
    CHECK(plan.Reason == OutputSkipReason::None);
}

TEST_CASE("複数のドットを含む名前は最後の拡張子だけ差し替える", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\my.photo.v2.png)", LR"(C:\out)", ImageFormat::Png,
        CollisionPolicy::Rename, NothingExists);

    CHECK(plan.Path == LR"(C:\out\my.photo.v2.png)");
}

TEST_CASE("Overwrite 方針は衝突しても同じパスを返す", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\photo.png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Overwrite, ExistsIn({ LR"(C:\out\photo.jpg)" }));

    CHECK(plan.Decision == OutputDecision::Overwrite);
    CHECK(plan.Path == LR"(C:\out\photo.jpg)");
}

TEST_CASE("Skip 方針は衝突したら理由を付けてスキップする", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\photo.png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Skip, ExistsIn({ LR"(C:\out\photo.jpg)" }));

    CHECK(plan.Decision == OutputDecision::Skip);
    CHECK(plan.Reason == OutputSkipReason::CollisionPolicySkip);
}

TEST_CASE("Rename 方針は空いている連番を探す", "[OutputNamer]")
{
    SECTION("最初の衝突では (2) を付ける")
    {
        OutputPlan const plan = PlanOutput(
            LR"(C:\in\photo.png)", LR"(C:\out)", ImageFormat::Jpeg,
            CollisionPolicy::Rename, ExistsIn({ LR"(C:\out\photo.jpg)" }));

        CHECK(plan.Decision == OutputDecision::Write);
        CHECK(plan.Path == LR"(C:\out\photo (2).jpg)");
    }

    SECTION("(2) も埋まっていれば (3) まで進む")
    {
        OutputPlan const plan = PlanOutput(
            LR"(C:\in\photo.png)", LR"(C:\out)", ImageFormat::Jpeg,
            CollisionPolicy::Rename,
            ExistsIn({ LR"(C:\out\photo.jpg)", LR"(C:\out\photo (2).jpg)" }));

        CHECK(plan.Path == LR"(C:\out\photo (3).jpg)");
    }
}

TEST_CASE("入出力が同一パスなら方針によらず必ずスキップする", "[OutputNamer]")
{
    // CLAUDE.md §4.4「入力と出力が同一パスに解決される場合は必ず Skip」
    auto const policy = GENERATE(
        CollisionPolicy::Overwrite, CollisionPolicy::Rename, CollisionPolicy::Skip);

    OutputPlan const plan = PlanOutput(
        LR"(C:\pics\photo.jpg)", LR"(C:\pics)", ImageFormat::Jpeg,
        policy, ExistsIn({ LR"(C:\pics\photo.jpg)" }));

    CHECK(plan.Decision == OutputDecision::Skip);
    CHECK(plan.Reason == OutputSkipReason::SameAsInput);
}

TEST_CASE("同一パスの判定は大文字小文字を無視する", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\Pics\Photo.JPG)", LR"(c:\pics)", ImageFormat::Jpeg,
        CollisionPolicy::Overwrite, ExistsIn({ LR"(c:\pics\Photo.jpg)" }));

    CHECK(plan.Decision == OutputDecision::Skip);
    CHECK(plan.Reason == OutputSkipReason::SameAsInput);
}

TEST_CASE("同一パスの判定は区切り文字と . を正規化する", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        L"C:/pics/photo.jpg", LR"(C:\pics\.)", ImageFormat::Jpeg,
        CollisionPolicy::Overwrite, NothingExists);

    CHECK(plan.Decision == OutputDecision::Skip);
    CHECK(plan.Reason == OutputSkipReason::SameAsInput);
}

TEST_CASE("末尾の (n) を解釈して次の番号に進める", "[OutputNamer]")
{
    // docs/decisions.md D-014
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\photo (2).png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, ExistsIn({ LR"(C:\out\photo (2).jpg)" }));

    CHECK(plan.Path == LR"(C:\out\photo (3).jpg)");
}

TEST_CASE("入れ子の (n) は末尾だけを解釈する", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\photo (2) (5).png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, ExistsIn({ LR"(C:\out\photo (2) (5).jpg)" }));

    CHECK(plan.Path == LR"(C:\out\photo (2) (6).jpg)");
}

TEST_CASE("連番とみなさない末尾はそのまま base として扱う", "[OutputNamer]")
{
    auto const entry = GENERATE(table<wchar_t const*, wchar_t const*>({
        { L"photo (0)",   LR"(C:\out\photo (0) (2).jpg)" },   // 0 は連番の開始値になり得ない
        { L"photo (-1)",  LR"(C:\out\photo (-1) (2).jpg)" },  // 符号付きは連番ではない
        { L"photo (abc)", LR"(C:\out\photo (abc) (2).jpg)" }, // 数字以外
        { L"photo(2)",    LR"(C:\out\photo(2) (2).jpg)" },    // 直前の空白がない
        { L"photo (2",    LR"(C:\out\photo (2 (2).jpg)" },    // 閉じ括弧がない
        { L"photo ()",    LR"(C:\out\photo () (2).jpg)" },    // 数字が空
        { L"photo (02)",  LR"(C:\out\photo (02) (2).jpg)" },  // 先頭ゼロは正規形ではない
        { L"photo ( 2)",  LR"(C:\out\photo ( 2) (2).jpg)" },  // 括弧内に空白
    }));

    std::wstring const stem = std::get<0>(entry);
    std::wstring const input = LR"(C:\in\)" + stem + L".png";
    std::wstring const occupied = LR"(C:\out\)" + stem + L".jpg";

    INFO("stem = " << Catch::StringMaker<std::wstring>::convert(stem));

    OutputPlan const plan = PlanOutput(
        input, LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, ExistsIn({ occupied.c_str() }));

    CHECK(plan.Path == std::get<1>(entry));
}

TEST_CASE("(n) だけの名前は base が空になるため連番とみなさない", "[OutputNamer]")
{
    // 連番として解釈すると先頭が空白のファイル名になってしまう
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\(2).png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, ExistsIn({ LR"(C:\out\(2).jpg)" }));

    CHECK(plan.Path == LR"(C:\out\(2) (2).jpg)");
}

TEST_CASE("桁数が過大な (n) は連番とみなさない", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\photo (99999999999999999999).png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename,
        ExistsIn({ LR"(C:\out\photo (99999999999999999999).jpg)" }));

    CHECK(plan.Path == LR"(C:\out\photo (99999999999999999999) (2).jpg)");
}

TEST_CASE("日本語のファイル名を扱える", "[OutputNamer]")
{
    OutputPlan const plan = PlanOutput(
        LR"(C:\写真\旅行 (2).png)", LR"(C:\出力)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, ExistsIn({ LR"(C:\出力\旅行 (2).jpg)" }));

    CHECK(plan.Path == LR"(C:\出力\旅行 (3).jpg)");
}

TEST_CASE("空きが見つからなければスキップする", "[OutputNamer]")
{
    // 実運用では起こらないが、無限ループさせないための歯止めを固定する
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\photo.png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, EverythingExists);

    CHECK(plan.Decision == OutputDecision::Skip);
    CHECK(plan.Reason == OutputSkipReason::CollisionPolicySkip);
}

TEST_CASE("入力パスが空でも出力先を決めて返す", "[OutputNamer]")
{
    // 入力と出力の同一判定は、片方が空でも比較が成り立つこと。
    OutputPlan const plan = PlanOutput(
        L"", LR"(C:\out)", ImageFormat::Png, CollisionPolicy::Rename, NothingExists);

    CHECK(plan.Decision == OutputDecision::Write);
    CHECK(plan.Path == LR"(C:\out\.png)");
    CHECK(plan.Reason == OutputSkipReason::None);
}

TEST_CASE("連番の手前に base が無い名前は連番とみなさない", "[OutputNamer]")
{
    // docs/decisions.md D-014: 解釈すると先頭が空白のファイル名を作ってしまう。
    OutputPlan const plan = PlanOutput(
        LR"(C:\in\ (12).png)", LR"(C:\out)", ImageFormat::Jpeg,
        CollisionPolicy::Rename, ExistsIn({ LR"(C:\out\ (12).jpg)" }));

    CHECK(plan.Decision == OutputDecision::Write);
    CHECK(plan.Path == LR"(C:\out\ (12) (2).jpg)");
}
