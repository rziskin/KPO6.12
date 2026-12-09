#include "HttpErrors.h"
#include "StorageExceptions.h"
#include "AppErrors.h"
#include "Utilities.h"

#include <ostream>
#include <syncstream>

namespace vyshbuild {

MissingFileError::MissingFileError()
    : std::invalid_argument("Send a multipart file field named file") {}

HttpErrorResponse map_exception(std::exception_ptr error, std::ostream& diagnostics) {
    try {
        if (error) {
            std::rethrow_exception(error);
        }
    } catch (const SubmissionProcessingError& exception) {
        return {exception.status(), "{\"error\":\"submission_processing_failed\",\"message\":\"A service could not complete the submission; inspect its saved state\",\"submission_id\":" +
            json_string(exception.submission_id()) + ",\"service\":" + json_string(exception.service()) +
            ",\"state_saved\":" + (exception.state_saved() ? "true" : "false") + "}"};
    } catch (const DependencyError& exception) {
        std::osyncstream(diagnostics) << "Dependency failed: " << exception.what() << '\n';
        return {exception.status(), "{\"error\":\"dependency_error\",\"message\":\"A required service is unavailable or returned an invalid response\",\"service\":" +
            json_string(exception.service()) + "}"};
    } catch (const ValidationError& exception) {
        return {400, "{\"error\":\"validation_error\",\"message\":" + json_string(exception.what()) + "}"};
    } catch (const NotFoundError&) {
        return {404, R"({"error":"not_found","message":"Requested record was not found"})"};
    } catch (const ConflictError&) {
        return {409, R"({"error":"conflict","message":"Identifier is already used by another record"})"};
    } catch (const PersistenceError& exception) {
        std::osyncstream(diagnostics) << "Persistence failed: " << exception.what() << '\n';
        return {500, R"({"error":"persistence_error","message":"Cannot access service records"})"};
    } catch (const MissingFileError&) {
        return {400, R"({"error":"missing_file","message":"Send a multipart file field named file"})"};
    } catch (const InvalidFileIdError&) {
        return {400, R"({"error":"invalid_file_id","message":"File id must contain exactly 32 lowercase hexadecimal characters"})"};
    } catch (const FileNotFoundError&) {
        return {404, R"({"error":"file_not_found","message":"Artifact not found"})"};
    } catch (const StorageError& exception) {
        std::osyncstream(diagnostics) << "Storage failed: " << exception.what() << '\n';
        return {500, R"({"error":"storage_error","message":"Cannot access artifact storage"})"};
    } catch (const std::exception& exception) {
        std::osyncstream(diagnostics) << "Request failed: " << exception.what() << '\n';
    } catch (...) {
        std::osyncstream(diagnostics) << "Request failed: unknown exception\n";
    }
    return {500, R"({"error":"internal_error","message":"Unexpected server error"})"};
}

}
