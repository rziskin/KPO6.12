#include "HttpErrors.h"
#include "AppErrors.h"
#include "StorageExceptions.h"
#include "TestSupport.h"

#include <sstream>
#include <vector>

namespace {

using test_support::require;
using vyshbuild::map_exception;

void client_errors() {
    struct Case {
        std::exception_ptr error;
        int status;
        std::string body;
    };
    const std::vector<Case> cases = {
        {std::make_exception_ptr(vyshbuild::MissingFileError()), 400,
         R"({"error":"missing_file","message":"Send a multipart file field named file"})"},
        {std::make_exception_ptr(vyshbuild::InvalidFileIdError("bad id")), 400,
         R"({"error":"invalid_file_id","message":"File id must contain exactly 32 lowercase hexadecimal characters"})"},
        {std::make_exception_ptr(vyshbuild::FileNotFoundError("missing")), 404,
         R"({"error":"file_not_found","message":"Artifact not found"})"}
    };
    for (const auto& item : cases) {
        std::ostringstream diagnostics;
        const auto result = map_exception(item.error, diagnostics);
        require(result.status == item.status, "Incorrect client error status");
        require(result.body == item.body, "Incorrect client error JSON");
        require(diagnostics.str().empty(), "Expected errors must not be logged as server failures");
    }
}

void storage_error_is_private() {
    std::ostringstream diagnostics;
    const auto result = map_exception(
        std::make_exception_ptr(vyshbuild::StorageError("private/disk/path")), diagnostics);
    require(result.status == 500, "Storage failure must be 500");
    require(result.body == R"({"error":"storage_error","message":"Cannot access artifact storage"})",
            "Incorrect storage error JSON");
    require(diagnostics.str().find("private/disk/path") != std::string::npos, "Diagnostic was lost");
    require(result.body.find("private/disk/path") == std::string::npos, "Internal path leaked");
}

void unexpected_standard_exception() {
    std::ostringstream diagnostics;
    const auto result = map_exception(std::make_exception_ptr(std::runtime_error("unexpected")), diagnostics);
    require(result.status == 500, "Unexpected error must be 500");
    require(result.body == R"({"error":"internal_error","message":"Unexpected server error"})",
            "Incorrect internal error JSON");
    require(diagnostics.str().find("unexpected") != std::string::npos, "Diagnostic was lost");
}

void unexpected_nonstandard_exception() {
    std::ostringstream diagnostics;
    const auto result = map_exception(std::make_exception_ptr(42), diagnostics);
    require(result.status == 500, "Nonstandard exception must be 500");
    require(result.body.find("internal_error") != std::string::npos, "Missing error code");
    require(diagnostics.str().find("unknown exception") != std::string::npos, "Diagnostic was lost");
}

void null_exception() {
    std::ostringstream diagnostics;
    const auto result = map_exception(nullptr, diagnostics);
    require(result.status == 500, "Null exception must be 500");
    require(result.body.find("internal_error") != std::string::npos, "Missing error code");
}


void application_errors() {
    std::ostringstream diagnostics;
    require(map_exception(std::make_exception_ptr(vyshbuild::ValidationError("bad input")), diagnostics).status == 400, "Validation must be 400");
    require(map_exception(std::make_exception_ptr(vyshbuild::NotFoundError("missing")), diagnostics).status == 404, "Missing record must be 404");
    require(map_exception(std::make_exception_ptr(vyshbuild::ConflictError("conflict")), diagnostics).status == 409, "Conflict must be 409");
}

void dependency_error_context() {
    std::ostringstream diagnostics;
    const auto result = map_exception(std::make_exception_ptr(vyshbuild::DependencyError("analysis", 503, "offline")), diagnostics);
    require(result.status == 503 && result.body.find("analysis") != std::string::npos, "Dependency context was lost");
}

void submission_error_context() {
    std::ostringstream diagnostics;
    const std::string id(32, 'a');
    const auto result = map_exception(std::make_exception_ptr(vyshbuild::SubmissionProcessingError(id, "gateway", 500, false)), diagnostics);
    require(result.status == 500 && result.body.find(id) != std::string::npos, "Submission id was lost");
    require(result.body.find("\"state_saved\":false") != std::string::npos, "Failed update was hidden");
}

void persistence_error_is_private() {
    std::ostringstream diagnostics;
    const auto result = map_exception(std::make_exception_ptr(vyshbuild::PersistenceError("private/path")), diagnostics);
    require(result.status == 500 && result.body.find("private/path") == std::string::npos, "Persistence detail leaked");
    require(diagnostics.str().find("private/path") != std::string::npos, "Persistence diagnostic was lost");
}

}

int main() {
    return test_support::run_tests({
        {"client_errors", client_errors},
        {"storage_error_is_private", storage_error_is_private},
        {"unexpected_standard_exception", unexpected_standard_exception},
        {"unexpected_nonstandard_exception", unexpected_nonstandard_exception},
        {"null_exception", null_exception},
        {"application_errors", application_errors},
        {"dependency_error_context", dependency_error_context},
        {"submission_error_context", submission_error_context},
        {"persistence_error_is_private", persistence_error_is_private}
    });
}
