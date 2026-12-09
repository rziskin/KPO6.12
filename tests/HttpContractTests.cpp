#include "AppErrors.h"
#include "FileStorage.h"
#include "HttpErrors.h"
#include "JsonCodec.h"
#include "StorageExceptions.h"
#include "StoreController.h"
#include "TestSupport.h"
#include "Utilities.h"
#include "WebSupport.h"

#include <httplib.h>
#include <sstream>
#include <regex>

namespace {

using namespace vyshbuild;
using test_support::require;
using test_support::require_throws;

/** Подготавливает уже разобранную multipart-форму; сетевой парсер проверяется отдельно. */
httplib::Request upload_request(const std::string& content) {
    httplib::Request request;
    request.set_header("Content-Type", "multipart/form-data; boundary=test-boundary");
    httplib::FormData file;
    file.name = "file";
    file.filename = "../../outside.bin";
    file.content_type = "application/octet-stream";
    file.content = content;
    request.form.files.emplace("file", std::move(file));
    return request;
}

void binary_upload_and_download() {
    test_support::TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    StoreController controller(storage);
    const std::string bytes("a\0\xffz", 4);
    const auto request = upload_request(bytes);
    httplib::Response uploaded;
    controller.upload(request, uploaded);
    const auto payload = Json::parse(uploaded.body);
    const auto id = payload.at("file_id").get<std::string>();
    require(uploaded.status == 201 && is_id(id), "Invalid upload response");
    require(payload.at("size") == bytes.size(), "Incorrect binary size");
    require(uploaded.get_header_value("Location") == "/files/" + id, "Missing artifact location");
    httplib::Response downloaded;
    controller.download(id, downloaded);
    require(downloaded.status == 200 && downloaded.body == bytes, "Binary download changed bytes");
    require(downloaded.get_header_value("Content-Type") == "application/octet-stream", "Wrong content type");
    require(downloaded.get_header_value("Content-Disposition").find(id + ".bin") != std::string::npos,
            "Unsafe download filename");
}

void empty_upload() {
    test_support::TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    StoreController controller(storage);
    httplib::Response response;
    controller.upload(upload_request(""), response);
    const auto payload = Json::parse(response.body);
    require(response.status == 201 && payload.at("size") == 0, "Empty upload must succeed");
    require(storage.load(payload.at("file_id").get<std::string>()).empty(), "Empty file changed");
}

void invalid_uploads() {
    test_support::TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    StoreController controller(storage);
    httplib::Response response;
    require_throws<MissingFileError>([&] { controller.upload(httplib::Request{}, response); }, "Missing file accepted");
    auto duplicate = upload_request("hello");
    duplicate.form.files.emplace("file", duplicate.form.get_file("file"));
    require_throws<ValidationError>([&] { controller.upload(duplicate, response); }, "Duplicate file accepted");
    const auto large = upload_request(std::string(max_file_size + 1, 'x'));
    require_throws<ValidationError>([&] { controller.upload(large, response); }, "Oversize file accepted");
    require(std::filesystem::is_empty(temporary.path()), "Invalid upload created artifacts");
}

void download_errors() {
    test_support::TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    StoreController controller(storage);
    httplib::Response response;
    require_throws<InvalidFileIdError>([&] { controller.download("../file", response); }, "Unsafe id accepted");
    require_throws<FileNotFoundError>([&] { controller.download(std::string(32, 'a'), response); }, "Missing file accepted");
}

void json_round_trip() {
    const AnalysisRequest request{new_id(), "Рома \"А\"", "дз3", new_id()};
    const auto parsed = analysis_request_from_json(Json::parse(to_json_value(request).dump()));
    require(parsed.student_id == request.student_id && parsed.artifact_id == request.artifact_id,
            "Analysis JSON round trip failed");
    const BuildReport report{request.submission_id, request.student_id, request.assignment_id,
                             request.artifact_id, utc_now(), false, 0, "cpp_main", "Пустой файл\n"};
    const auto encoded = to_json_value(report);
    const auto restored = report_from_json(Json::parse(encoded.dump()));
    require(!restored.passed && restored.details == report.details, "Report round trip failed");
    require(encoded.at("status") == "completed", "Negative check confused with service failure");
    Submission submission;
    submission.id = request.submission_id;
    const auto pending = to_json_value(submission);
    require(pending.at("artifact_id").is_null() && pending.at("error").is_null(), "Missing values must be null");
}

void malformed_report() {
    const BuildReport report{new_id(), "student", "dz3", new_id(), utc_now(), true, 1, "cpp_main", "ok"};
    for (const Json& size : {Json(-1), Json(0.5), Json(max_file_size + 1), Json("1")}) {
        auto value = to_json_value(report);
        value["size_bytes"] = size;
        require_throws<ValidationError>([&] { report_from_json(value); }, "Invalid size accepted");
    }
    auto value = to_json_value(report);
    value.erase("passed");
    require_throws<Json::exception>([&] { report_from_json(value); }, "Missing required field accepted");
    value = to_json_value(report);
    value["status"] = "pending";
    require_throws<ValidationError>([&] { report_from_json(value); }, "Pending report accepted");
}

void error_json_contract() {
    std::ostringstream diagnostics;
    const std::string message = "Поле \"name\": неверно\n";
    auto response = map_exception(std::make_exception_ptr(ValidationError(message)), diagnostics);
    require(response.status == 400 && Json::parse(response.body).at("message") == message,
            "Error message escaped incorrectly");
    const auto id = new_id();
    response = map_exception(std::make_exception_ptr(SubmissionProcessingError(id, "analysis", 503, false)), diagnostics);
    const auto body = Json::parse(response.body);
    require(response.status == 503 && body.at("submission_id") == id, "Submission error lost identity");
    require(body.at("state_saved").is_boolean() && !body.at("state_saved").get<bool>(), "Wrong state_saved type");
}

void route_parameter_encoding() {
    httplib::Request request;
    const std::regex route(R"(/assignments/([^/]+)/reports)");
    request.path = "/assignments/дз3/reports";
    require(std::regex_match(request.path, request.matches, route), "Fixture does not match route");
    require(route_parameter(request) == "дз3", "Valid UTF-8 changed");
    request.path = std::string("/assignments/") + '\xff' + "/reports";
    require(std::regex_match(request.path, request.matches, route), "Invalid UTF-8 fixture does not match");
    require_throws<ValidationError>([&] { route_parameter(request); }, "Invalid UTF-8 accepted");
}

void summary_json_contract() {
    Submission pending;
    pending.id = new_id();
    pending.student_id = "student";
    pending.assignment_id = "dz3";
    const AssignmentReport report{"dz3", {1, 0, 0, 1, 0}, {{pending, std::nullopt}}};
    const auto value = Json::parse(to_json_value(report).dump());
    require(value.at("summary").at("total") == 1 && value.at("summary").at("processing") == 1,
            "Summary counts changed during serialization");
    require(value.at("results").at(0).at("report").is_null(), "Missing report must be null");
    require(value.at("results").at(0).at("submission").at("id") == pending.id, "Submission row changed");
}

}

int main() {
    return test_support::run_tests({
        {"binary_upload_and_download", binary_upload_and_download},
        {"empty_upload", empty_upload},
        {"invalid_uploads", invalid_uploads},
        {"download_errors", download_errors},
        {"json_round_trip", json_round_trip},
        {"malformed_report", malformed_report},
        {"error_json_contract", error_json_contract},
        {"route_parameter_encoding", route_parameter_encoding},
        {"summary_json_contract", summary_json_contract}
    });
}
