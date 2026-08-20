#include "third_party/catch2/catch_amalgamated.hpp"

#include <ConversionResult.h>

#include <winerror.h>
#include <wincodec.h>

using Katachi::Core::ClassifyHresult;
using Katachi::Core::ConversionErrorKind;
using Katachi::Core::ConversionResult;
using Katachi::Core::ConversionStatus;
using Katachi::Core::MakeFailure;
using Katachi::Core::MakeSkipped;
using Katachi::Core::MakeSuccess;
using Katachi::Core::OutputSkipReason;

TEST_CASE("成功した HRESULT はエラー無しに分類される", "[ConversionResult]")
{
    CHECK(ClassifyHresult(S_OK) == ConversionErrorKind::None);
    CHECK(ClassifyHresult(S_FALSE) == ConversionErrorKind::None);
}

TEST_CASE("ファイルが見つからない失敗を分類する", "[ConversionResult]")
{
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)) == ConversionErrorKind::FileNotFound);
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND)) == ConversionErrorKind::FileNotFound);
}

TEST_CASE("アクセスできない失敗を分類する", "[ConversionResult]")
{
    CHECK(ClassifyHresult(E_ACCESSDENIED) == ConversionErrorKind::AccessDenied);
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION)) == ConversionErrorKind::AccessDenied);
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_WRITE_PROTECT)) == ConversionErrorKind::AccessDenied);
}

TEST_CASE("コーデックが無い失敗は未対応フォーマットに分類される", "[ConversionResult]")
{
    CHECK(ClassifyHresult(WINCODEC_ERR_COMPONENTNOTFOUND) == ConversionErrorKind::UnsupportedFormat);
    CHECK(ClassifyHresult(WINCODEC_ERR_UNKNOWNIMAGEFORMAT) == ConversionErrorKind::UnsupportedFormat);
    CHECK(ClassifyHresult(WINCODEC_ERR_UNSUPPORTEDPIXELFORMAT) == ConversionErrorKind::UnsupportedFormat);
}

TEST_CASE("画像データが壊れている失敗を分類する", "[ConversionResult]")
{
    CHECK(ClassifyHresult(WINCODEC_ERR_BADHEADER) == ConversionErrorKind::CorruptedInput);
    CHECK(ClassifyHresult(WINCODEC_ERR_BADIMAGE) == ConversionErrorKind::CorruptedInput);
    CHECK(ClassifyHresult(WINCODEC_ERR_BADSTREAMDATA) == ConversionErrorKind::CorruptedInput);
}

TEST_CASE("メモリ不足とディスク不足を区別する", "[ConversionResult]")
{
    CHECK(ClassifyHresult(E_OUTOFMEMORY) == ConversionErrorKind::OutOfMemory);
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_NOT_ENOUGH_MEMORY)) == ConversionErrorKind::OutOfMemory);
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_DISK_FULL)) == ConversionErrorKind::DiskFull);
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_HANDLE_DISK_FULL)) == ConversionErrorKind::DiskFull);
}

TEST_CASE("キャンセルは E_ABORT と ERROR_CANCELLED の双方を受ける", "[ConversionResult]")
{
    CHECK(ClassifyHresult(E_ABORT) == ConversionErrorKind::Cancelled);
    CHECK(ClassifyHresult(HRESULT_FROM_WIN32(ERROR_CANCELLED)) == ConversionErrorKind::Cancelled);
}

TEST_CASE("表に無い失敗は Unknown に落ちる", "[ConversionResult]")
{
    CHECK(ClassifyHresult(E_UNEXPECTED) == ConversionErrorKind::Unknown);
    CHECK(ClassifyHresult(winrt::hresult{ static_cast<int32_t>(0x80041234) }) == ConversionErrorKind::Unknown);
}

TEST_CASE("成功の結果は出力パスを持ちエラーを持たない", "[ConversionResult]")
{
    ConversionResult const result = MakeSuccess(LR"(C:\in\photo.png)", LR"(C:\out\photo.jpg)");

    CHECK(result.Status == ConversionStatus::Succeeded);
    CHECK(result.Error == ConversionErrorKind::None);
    CHECK(result.SkipReason == OutputSkipReason::None);
    CHECK(result.InputPath == LR"(C:\in\photo.png)");
    CHECK(result.OutputPath == LR"(C:\out\photo.jpg)");
}

TEST_CASE("スキップの結果は理由を保持する", "[ConversionResult]")
{
    ConversionResult const result = MakeSkipped(
        LR"(C:\in\photo.png)", LR"(C:\in\photo.png)", OutputSkipReason::SameAsInput);

    CHECK(result.Status == ConversionStatus::Skipped);
    CHECK(result.Error == ConversionErrorKind::None);
    CHECK(result.SkipReason == OutputSkipReason::SameAsInput);
}

TEST_CASE("失敗の結果は分類済みの種別と生の HRESULT を持つ", "[ConversionResult]")
{
    ConversionResult const result = MakeFailure(
        LR"(C:\in\broken.jpg)", LR"(C:\out\broken.png)", WINCODEC_ERR_BADIMAGE);

    CHECK(result.Status == ConversionStatus::Failed);
    CHECK(result.Error == ConversionErrorKind::CorruptedInput);
    // 生値はログ専用。UI には見せない (CLAUDE.md §4.6)。
    CHECK(result.RawHresult == winrt::hresult{ WINCODEC_ERR_BADIMAGE });
}
