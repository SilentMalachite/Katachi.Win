#include "pch.h"

#include "OutputNamer.h"

#include <windows.h>

#include <filesystem>

namespace Katachi::Core
{
    namespace
    {
        // 連番として認める桁数の上限。これを超える数字列は名前の一部とみなす。
        constexpr size_t kMaxCounterDigits = 9;

        // 空き番号を探す試行回数の上限。実運用でここに届くことはないが、
        // exists が常に true を返す場合に無限ループさせないための歯止め。
        constexpr uint32_t kMaxRenameAttempts = 10000;

        std::wstring Normalize(std::filesystem::path path)
        {
            return path.lexically_normal().make_preferred().wstring();
        }

        // Windows のファイル名比較に合わせて序数比較で大文字小文字を無視する。
        bool SamePath(std::wstring_view left, std::wstring_view right) noexcept
        {
            if (left.empty() || right.empty())
            {
                return left == right;
            }

            return ::CompareStringOrdinal(
                left.data(), static_cast<int>(left.size()),
                right.data(), static_cast<int>(right.size()),
                TRUE) == CSTR_EQUAL;
        }

        struct StemCounter
        {
            std::wstring Base;
            uint32_t Next;  // 次に試す番号
        };

        // "photo (2)" を { "photo", 3 } に分解する (docs/decisions.md D-014)。
        // 連番として解釈できない形なら { 元の stem, 2 } を返す。
        StemCounter SplitCounter(std::wstring const& stem)
        {
            StemCounter const noCounter{ stem, 2 };

            // 最小の連番形は "a (1)" の 5 文字
            if (stem.size() < 5 || stem.back() != L')')
            {
                return noCounter;
            }

            size_t const open = stem.rfind(L'(');
            if (open == std::wstring::npos || open == 0 || stem[open - 1] != L' ')
            {
                return noCounter;
            }

            // 空白の手前に base が必要。先頭が空白のファイル名を作らないため。
            size_t const baseLength = open - 1;
            if (baseLength == 0)
            {
                return noCounter;
            }

            std::wstring_view const digits{ stem.data() + open + 1, stem.size() - open - 2 };
            if (digits.empty() || digits.size() > kMaxCounterDigits || digits.front() == L'0')
            {
                return noCounter;
            }

            uint32_t value = 0;
            for (wchar_t const c : digits)
            {
                if (c < L'0' || c > L'9')
                {
                    return noCounter;
                }
                value = value * 10 + static_cast<uint32_t>(c - L'0');
            }

            return StemCounter{ stem.substr(0, baseLength), value + 1 };
        }

        // 連番の最小桁数。これを超える番号はそのまま桁が伸びる (D-032)。
        constexpr size_t kSequenceDigits = 3;

        // 連番モードの stem を組み立てる。区切りの _ は前に置く名前があるときだけ入れる。
        std::wstring MakeStem(std::wstring original, NamingSpec const& naming, uint32_t const number)
        {
            if (naming.Rule != NamingRule::Sequential)
            {
                return original;
            }

            std::wstring digits = std::to_wstring(number);
            if (digits.size() < kSequenceDigits)
            {
                digits.insert(0, kSequenceDigits - digits.size(), L'0');
            }

            std::wstring name = naming.Prefix + original;
            if (!name.empty())
            {
                name += L'_';
            }

            return name + digits;
        }

        std::wstring BuildPath(std::filesystem::path const& folder,
                               std::wstring_view stem,
                               std::wstring_view extension)
        {
            return Normalize(folder / (std::wstring{ stem } + std::wstring{ extension }));
        }

        // 空いている連番のパスを返す。見つからなければ空。
        std::wstring FindFreeName(std::filesystem::path const& folder,
                                  std::wstring const& stem,
                                  std::wstring_view extension,
                                  PathExistsFn const& exists)
        {
            StemCounter const split = SplitCounter(stem);

            for (uint32_t attempt = 0; attempt < kMaxRenameAttempts; ++attempt)
            {
                std::wstring const numbered =
                    split.Base + L" (" + std::to_wstring(split.Next + attempt) + L")";
                std::wstring candidate = BuildPath(folder, numbered, extension);

                if (!exists(candidate))
                {
                    return candidate;
                }
            }

            return {};
        }
    }

    OutputPlan PlanOutput(std::wstring_view inputPath,
                          std::wstring_view outputFolder,
                          ImageFormat targetFormat,
                          CollisionPolicy policy,
                          PathExistsFn const& exists,
                          NamingSpec const& naming,
                          uint32_t const sequenceNumber)
    {
        std::filesystem::path const input{ inputPath };
        std::filesystem::path const folder{ outputFolder };

        std::wstring const stem = MakeStem(input.stem().wstring(), naming, sequenceNumber);
        std::wstring_view const extension = DefaultExtension(targetFormat);
        std::wstring const candidate = BuildPath(folder, stem, extension);

        // §4.4: 入力と出力が同一パスに解決される場合は方針によらず必ず Skip
        if (SamePath(candidate, Normalize(input)))
        {
            return OutputPlan{ OutputDecision::Skip, candidate, OutputSkipReason::SameAsInput };
        }

        if (!exists(candidate))
        {
            return OutputPlan{ OutputDecision::Write, candidate, OutputSkipReason::None };
        }

        if (policy == CollisionPolicy::Overwrite)
        {
            return OutputPlan{ OutputDecision::Overwrite, candidate, OutputSkipReason::None };
        }

        if (policy == CollisionPolicy::Skip)
        {
            return OutputPlan{ OutputDecision::Skip, candidate, OutputSkipReason::CollisionPolicySkip };
        }

        std::wstring free = FindFreeName(folder, stem, extension, exists);
        if (free.empty())
        {
            return OutputPlan{ OutputDecision::Skip, candidate, OutputSkipReason::CollisionPolicySkip };
        }

        return OutputPlan{ OutputDecision::Write, std::move(free), OutputSkipReason::None };
    }
}
