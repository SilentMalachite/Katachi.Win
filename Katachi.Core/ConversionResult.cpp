#include "pch.h"

#include "ConversionResult.h"

#include <winerror.h>
#include <wincodec.h>

namespace Katachi::Core
{
    namespace
    {
        struct ErrorEntry
        {
            int32_t Hresult;
            ConversionErrorKind Kind;
        };

        // ここに無い値は Unknown に落ちる。実機で頻出する値が見つかったら追加する。
        constexpr ErrorEntry kErrors[]{
            { HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND),     ConversionErrorKind::FileNotFound },
            { HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND),     ConversionErrorKind::FileNotFound },
            { HRESULT_FROM_WIN32(ERROR_INVALID_NAME),       ConversionErrorKind::FileNotFound },

            { E_ACCESSDENIED,                               ConversionErrorKind::AccessDenied },
            { HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION),  ConversionErrorKind::AccessDenied },
            { HRESULT_FROM_WIN32(ERROR_LOCK_VIOLATION),     ConversionErrorKind::AccessDenied },
            { HRESULT_FROM_WIN32(ERROR_WRITE_PROTECT),      ConversionErrorKind::AccessDenied },

            { WINCODEC_ERR_COMPONENTNOTFOUND,               ConversionErrorKind::UnsupportedFormat },
            { WINCODEC_ERR_UNKNOWNIMAGEFORMAT,              ConversionErrorKind::UnsupportedFormat },
            { WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT,          ConversionErrorKind::UnsupportedFormat },
            { WINCODEC_ERR_UNSUPPORTEDOPERATION,            ConversionErrorKind::UnsupportedFormat },

            { WINCODEC_ERR_BADHEADER,                       ConversionErrorKind::CorruptedInput },
            { WINCODEC_ERR_BADIMAGE,                        ConversionErrorKind::CorruptedInput },
            { WINCODEC_ERR_BADMETADATAHEADER,               ConversionErrorKind::CorruptedInput },
            { WINCODEC_ERR_BADSTREAMDATA,                   ConversionErrorKind::CorruptedInput },

            { E_OUTOFMEMORY,                                ConversionErrorKind::OutOfMemory },
            { HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY),  ConversionErrorKind::OutOfMemory },

            { HRESULT_FROM_WIN32(ERROR_DISK_FULL),          ConversionErrorKind::DiskFull },
            { HRESULT_FROM_WIN32(ERROR_HANDLE_DISK_FULL),   ConversionErrorKind::DiskFull },
            { STG_E_MEDIUMFULL,                             ConversionErrorKind::DiskFull },

            { E_ABORT,                                      ConversionErrorKind::Cancelled },
            { HRESULT_FROM_WIN32(ERROR_CANCELLED),          ConversionErrorKind::Cancelled },
        };
    }

    ConversionErrorKind ClassifyHresult(winrt::hresult const hr) noexcept
    {
        if (hr >= 0)
        {
            return ConversionErrorKind::None;
        }

        for (ErrorEntry const& entry : kErrors)
        {
            if (entry.Hresult == hr)
            {
                return entry.Kind;
            }
        }

        return ConversionErrorKind::Unknown;
    }

    ConversionResult MakeSuccess(std::wstring_view const inputPath, std::wstring_view const outputPath)
    {
        ConversionResult result;
        result.Status = ConversionStatus::Succeeded;
        result.InputPath = inputPath;
        result.OutputPath = outputPath;
        return result;
    }

    ConversionResult MakeSkipped(std::wstring_view const inputPath,
                                 std::wstring_view const outputPath,
                                 OutputSkipReason const reason)
    {
        ConversionResult result;
        result.Status = ConversionStatus::Skipped;
        result.SkipReason = reason;
        result.InputPath = inputPath;
        result.OutputPath = outputPath;
        return result;
    }

    ConversionResult MakeFailure(std::wstring_view const inputPath,
                                 std::wstring_view const outputPath,
                                 winrt::hresult const hr)
    {
        ConversionResult result;
        result.Status = ConversionStatus::Failed;
        result.Error = ClassifyHresult(hr);
        result.InputPath = inputPath;
        result.OutputPath = outputPath;
        result.RawHresult = hr;
        return result;
    }
}
