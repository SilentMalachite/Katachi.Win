#include "pch.h"

#include "BatchConverter.h"

#include "ImageConverter.h"
#include "OutputNamer.h"

#include <filesystem>

namespace Katachi::Core
{
    namespace
    {
        bool PathExists(std::wstring_view const path)
        {
            std::error_code error;
            return std::filesystem::exists(std::filesystem::path{ path }, error);
        }

        // 出力先を決めてから 1 件変換する。例外はここより内側で止まる。
        ConversionResult ConvertOne(std::wstring const& inputPath,
                                    std::wstring const& outputFolder,
                                    ConversionOptions const& options,
                                    uint32_t const sequenceNumber)
        {
            OutputPlan const plan = PlanOutput(inputPath, outputFolder, options.TargetFormat,
                                               options.Collision, PathExists,
                                               options.Naming, sequenceNumber);

            if (plan.Decision == OutputDecision::Skip)
            {
                return MakeSkipped(inputPath, plan.Path, plan.Reason);
            }

            return Convert(inputPath, plan.Path, plan.Decision == OutputDecision::Overwrite, options);
        }
    }

    winrt::Windows::Foundation::IAsyncAction ConvertBatchAsync(
        std::vector<std::wstring> inputPaths,
        std::wstring outputFolder,
        ConversionOptions options,
        BatchProgressCallback progress)
    {
        auto cancellation = co_await winrt::get_cancellation_token();

        // Convert は同期に待つため、呼び出し元のスレッドを塞がない (D-018)。
        co_await winrt::resume_background();

        auto const total = static_cast<uint32_t>(inputPaths.size());
        uint32_t completed = 0;

        for (std::wstring const& inputPath : inputPaths)
        {
            // §4.3: 中断はファイルの境界でだけ行う。書き込みの途中では止めない。
            if (cancellation())
            {
                co_return;
            }

            // 連番は入力の並び順に振る。完了件数とそのまま同じ番号になる。
            uint32_t const number = ++completed;

            BatchProgress const notification{
                number, total, ConvertOne(inputPath, outputFolder, options, number) };

            if (progress)
            {
                progress(notification);
            }
        }
    }
}
