#include "third_party/catch2/catch_amalgamated.hpp"

#include "TestImages.h"

#include <BatchConverter.h>

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

using Katachi::Core::BatchProgress;
using Katachi::Core::CollisionPolicy;
using Katachi::Core::ConversionErrorKind;
using Katachi::Core::ConversionOptions;
using Katachi::Core::ConversionStatus;
using Katachi::Core::ConvertBatchAsync;
using Katachi::Core::ImageFormat;
using Katachi::Core::NamingRule;
using Katachi::Core::OutputSkipReason;
using Katachi::Core::PixelSize;
using TestImages::TempFolder;

namespace
{
    ConversionOptions To(ImageFormat const format)
    {
        ConversionOptions options;
        options.TargetFormat = format;
        return options;
    }

    // folder に source-0.png … を作り、そのパスを返す。
    std::vector<std::wstring> WriteSources(TempFolder const& folder, size_t const count)
    {
        std::vector<std::wstring> paths;
        for (size_t i = 0; i < count; ++i)
        {
            paths.push_back(TestImages::WriteImage(
                folder.Child(L"source-" + std::to_wstring(i) + L".png"),
                ImageFormat::Png, PixelSize{ 16, 8 }));
        }
        return paths;
    }

    std::vector<std::wstring> FileNamesIn(std::wstring_view const folder)
    {
        std::vector<std::wstring> names;
        for (auto const& entry : std::filesystem::directory_iterator{ folder })
        {
            if (entry.is_regular_file())
            {
                names.push_back(entry.path().filename().wstring());
            }
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    // 進捗コールバックの中でバッチを足止めし、テスト側の合図で再開させる。
    // キャンセルの瞬間をタイミングに頼らず固定するために使う。
    class ProgressGate
    {
    public:
        void ArriveAndWait()
        {
            std::unique_lock lock{ m_mutex };
            m_arrived = true;
            m_signal.notify_all();
            m_signal.wait(lock, [this] { return m_released; });
        }

        // 実装が壊れていてもテストが固まらないよう、待ちには上限を置く。
        bool WaitForArrival()
        {
            std::unique_lock lock{ m_mutex };
            return m_signal.wait_for(lock, std::chrono::seconds{ 30 }, [this] { return m_arrived; });
        }

        void Release()
        {
            {
                std::lock_guard const lock{ m_mutex };
                m_released = true;
            }
            m_signal.notify_all();
        }

    private:
        std::mutex m_mutex;
        std::condition_variable m_signal;
        bool m_arrived = false;
        bool m_released = false;
    };
}

TEST_CASE("全件を変換し、進捗が 1 から件数まで単調増加する", "[BatchConverter]")
{
    TempFolder const source;
    TempFolder const destination;
    std::vector<std::wstring> const inputs = WriteSources(source, 3);

    std::vector<BatchProgress> seen;
    ConvertBatchAsync(inputs, destination.Path(), To(ImageFormat::Jpeg),
        [&seen](BatchProgress const& progress) { seen.push_back(progress); }).get();

    REQUIRE(seen.size() == 3);
    for (uint32_t i = 0; i < seen.size(); ++i)
    {
        CAPTURE(i);
        CHECK(seen[i].Completed == i + 1);
        CHECK(seen[i].Total == 3);
        CHECK(seen[i].Result.Status == ConversionStatus::Succeeded);
        CHECK(seen[i].Result.InputPath == inputs[i]);
        CHECK(TestImages::CanDecode(seen[i].Result.OutputPath));
    }

    CHECK(FileNamesIn(destination.Path()).size() == 3);
}

TEST_CASE("1 件失敗しても残りが処理される", "[BatchConverter]")
{
    TempFolder const source;
    TempFolder const destination;

    std::vector<std::wstring> const inputs{
        TestImages::WriteImage(source.Child(L"first.png"), ImageFormat::Png, PixelSize{ 16, 8 }),
        TestImages::WriteCorruptedFile(source.Child(L"broken.png"), ImageFormat::Png),
        TestImages::WriteImage(source.Child(L"third.png"), ImageFormat::Png, PixelSize{ 16, 8 }),
    };

    std::vector<BatchProgress> seen;
    ConvertBatchAsync(inputs, destination.Path(), To(ImageFormat::Jpeg),
        [&seen](BatchProgress const& progress) { seen.push_back(progress); }).get();

    REQUIRE(seen.size() == 3);
    CHECK(seen[0].Result.Status == ConversionStatus::Succeeded);

    CHECK(seen[1].Result.Status == ConversionStatus::Failed);
    CHECK(seen[1].Result.Error != ConversionErrorKind::None);

    CHECK(seen[2].Result.Status == ConversionStatus::Succeeded);
    CHECK(FileNamesIn(destination.Path()) == std::vector<std::wstring>{ L"first.jpg", L"third.jpg" });
}

TEST_CASE("キャンセルすると残りは処理されず、部分出力も残らない", "[BatchConverter]")
{
    TempFolder const source;
    TempFolder const destination;
    std::vector<std::wstring> const inputs = WriteSources(source, 4);

    ProgressGate gate;
    std::vector<BatchProgress> seen;

    // 1 件目の通知でバッチを足止めし、その間にキャンセルする。
    auto action = ConvertBatchAsync(inputs, destination.Path(), To(ImageFormat::Jpeg),
        [&seen, &gate](BatchProgress const& progress)
        {
            seen.push_back(progress);
            gate.ArriveAndWait();
        });

    bool const arrived = gate.WaitForArrival();
    action.Cancel();
    gate.Release();
    REQUIRE(arrived);

    CHECK_THROWS_AS(action.get(), winrt::hresult_canceled);

    CHECK(seen.size() == 1);

    // 書き終わった 1 件だけが残り、途中まで書かれたファイルは 1 つも残らない。
    std::vector<std::wstring> const names = FileNamesIn(destination.Path());
    REQUIRE(names == std::vector<std::wstring>{ L"source-0.jpg" });
    CHECK(TestImages::CanDecode(destination.Child(names.front())));
}

TEST_CASE("空のリストは何も通知せずに完了する", "[BatchConverter]")
{
    TempFolder const destination;

    uint32_t notifications = 0;
    ConvertBatchAsync({}, destination.Path(), To(ImageFormat::Png),
        [&notifications](BatchProgress const&) { ++notifications; }).get();

    CHECK(notifications == 0);
    CHECK(FileNamesIn(destination.Path()).empty());
}

TEST_CASE("進捗コールバックが空でも変換できる", "[BatchConverter]")
{
    TempFolder const source;
    TempFolder const destination;
    std::vector<std::wstring> const inputs = WriteSources(source, 2);

    ConvertBatchAsync(inputs, destination.Path(), To(ImageFormat::Png), nullptr).get();

    CHECK(FileNamesIn(destination.Path()).size() == 2);
}

TEST_CASE("同名の入力は Rename で連番になる", "[BatchConverter]")
{
    TempFolder const first;
    TempFolder const second;
    TempFolder const destination;

    std::vector<std::wstring> const inputs{
        TestImages::WriteImage(first.Child(L"photo.png"), ImageFormat::Png, PixelSize{ 16, 8 }),
        TestImages::WriteImage(second.Child(L"photo.png"), ImageFormat::Png, PixelSize{ 16, 8 }),
    };

    std::vector<BatchProgress> seen;
    ConvertBatchAsync(inputs, destination.Path(), To(ImageFormat::Jpeg),
        [&seen](BatchProgress const& progress) { seen.push_back(progress); }).get();

    REQUIRE(seen.size() == 2);
    CHECK(seen[0].Result.Status == ConversionStatus::Succeeded);
    CHECK(seen[1].Result.Status == ConversionStatus::Succeeded);
    CHECK(FileNamesIn(destination.Path()) == std::vector<std::wstring>{ L"photo (2).jpg", L"photo.jpg" });
}

TEST_CASE("入力と出力が同じパスになる 1 件はスキップされる", "[BatchConverter]")
{
    TempFolder const folder;
    std::vector<std::wstring> const inputs{
        TestImages::WriteImage(folder.Child(L"keep.png"), ImageFormat::Png, PixelSize{ 16, 8 }),
    };

    std::vector<BatchProgress> seen;
    ConvertBatchAsync(inputs, folder.Path(), To(ImageFormat::Png),
        [&seen](BatchProgress const& progress) { seen.push_back(progress); }).get();

    REQUIRE(seen.size() == 1);
    CHECK(seen[0].Result.Status == ConversionStatus::Skipped);
    CHECK(seen[0].Result.SkipReason == OutputSkipReason::SameAsInput);
    CHECK(FileNamesIn(folder.Path()) == std::vector<std::wstring>{ L"keep.png" });
}

TEST_CASE("衝突方針が Skip なら既存の出力を壊さない", "[BatchConverter]")
{
    TempFolder const source;
    TempFolder const destination;

    std::vector<std::wstring> const inputs{
        TestImages::WriteImage(source.Child(L"photo.png"), ImageFormat::Png, PixelSize{ 16, 8 }),
    };
    // 出力先に別寸法の同名ファイルを先に置いておく。
    std::wstring const existing = TestImages::WriteImage(
        destination.Child(L"photo.png"), ImageFormat::Png, PixelSize{ 40, 20 });

    ConversionOptions options = To(ImageFormat::Png);
    options.Collision = CollisionPolicy::Skip;

    std::vector<BatchProgress> seen;
    ConvertBatchAsync(inputs, destination.Path(), options,
        [&seen](BatchProgress const& progress) { seen.push_back(progress); }).get();

    REQUIRE(seen.size() == 1);
    CHECK(seen[0].Result.Status == ConversionStatus::Skipped);
    CHECK(seen[0].Result.SkipReason == OutputSkipReason::CollisionPolicySkip);
    CHECK(TestImages::ReadSize(existing) == PixelSize{ 40, 20 });
}

TEST_CASE("衝突方針が Overwrite なら既存の出力を置き換える", "[BatchConverter]")
{
    TempFolder const source;
    TempFolder const destination;

    std::vector<std::wstring> const inputs{
        TestImages::WriteImage(source.Child(L"photo.png"), ImageFormat::Png, PixelSize{ 16, 8 }),
    };
    std::wstring const existing = TestImages::WriteImage(
        destination.Child(L"photo.png"), ImageFormat::Png, PixelSize{ 40, 20 });

    ConversionOptions options = To(ImageFormat::Png);
    options.Collision = CollisionPolicy::Overwrite;

    ConvertBatchAsync(inputs, destination.Path(), options, nullptr).get();

    CHECK(FileNamesIn(destination.Path()) == std::vector<std::wstring>{ L"photo.png" });
    CHECK(TestImages::ReadSize(existing) == PixelSize{ 16, 8 });
}

TEST_CASE("連番は入力の並び順に 1 から振られる", "[BatchConverter]")
{
    TempFolder const source;
    TempFolder const destination;
    std::vector<std::wstring> const inputs = WriteSources(source, 3);

    ConversionOptions options = To(ImageFormat::Jpeg);
    options.Naming.Rule = NamingRule::Sequential;
    options.Naming.Prefix = L"img-";

    ConvertBatchAsync(inputs, destination.Path(), options, nullptr).get();

    CHECK(FileNamesIn(destination.Path()) == std::vector<std::wstring>{
        L"img-source-0_001.jpg", L"img-source-1_002.jpg", L"img-source-2_003.jpg" });
}
