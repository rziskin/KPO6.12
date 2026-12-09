#include "HttpClients.h"
#include "AppErrors.h"
#include "JsonCodec.h"
#include "Utilities.h"

#include <httplib.h>
#include <utility>

namespace vyshbuild {
namespace {

void configure_client(httplib::Client& client) {
    client.set_connection_timeout(2, 0);
    client.set_read_timeout(10, 0);
    client.set_write_timeout(10, 0);
    client.set_max_timeout(15000);
    client.set_payload_max_length(max_request_size);
    client.set_follow_location(false);
}

/** При чтении объекта 404 сохраняет смысл NotFoundError, остальные сбои становятся DependencyError. */
void require_success(const httplib::Result& result, const std::string& service,
                     int expected, bool allow_not_found = false) {
    if (!result) {
        throw DependencyError(service, 503, service + " is unavailable or did not return a response in time");
    }
    if (allow_not_found && result->status == 404) throw NotFoundError("Requested object was not found");
    if (result->status != expected) {
        const int status = result->status == 504 ? 504 : result->status == 503 ? 503 : 502;
        throw DependencyError(service, status, service + " returned HTTP " + std::to_string(result->status));
    }
}

std::string encode_segment(const std::string& value) {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string result;
    for (unsigned char c : value) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            result += static_cast<char>(c);
        } else {
            result += '%';
            result += hex[c >> 4];
            result += hex[c & 15];
        }
    }
    return result;
}

BuildReport decode_remote_report(const std::string& body) {
    try {
        return report_from_json(Json::parse(body));
    } catch (const std::exception&) {
        throw DependencyError("analysis", 502, "Analysis returned an invalid report");
    }
}

}

HttpArtifactClient::HttpArtifactClient(std::string base_url) : base_url_(std::move(base_url)) {}

std::string HttpArtifactClient::put(const std::string& content) {
    httplib::Client client(base_url_);
    configure_client(client);
    const httplib::UploadFormDataItems items{{"file", content, "artifact.bin", "application/octet-stream"}};
    const auto result = client.Post("/files", items);
    require_success(result, "store", 201);
    try {
        const auto value = Json::parse(result->body);
        const auto id = value.at("file_id").get<std::string>();
        require_id(id);
        const auto& size = value.at("size");
        if (!size.is_number_integer() || size != content.size()) throw ValidationError("Invalid stored size");
        return id;
    } catch (const std::exception&) {
        throw DependencyError("store", 502, "Store returned an invalid upload response");
    }
}

std::string HttpArtifactClient::get(const std::string& id) {
    require_id(id);
    httplib::Client client(base_url_);
    configure_client(client);
    const auto result = client.Get("/files/" + id);
    require_success(result, "store", 200, true);
    return result->body;
}

HttpAnalysisClient::HttpAnalysisClient(std::string base_url) : base_url_(std::move(base_url)) {}

BuildReport HttpAnalysisClient::analyze(const AnalysisRequest& request) {
    httplib::Client client(base_url_);
    configure_client(client);
    const auto result = client.Post("/analyze", to_json_value(request).dump(), "application/json");
    require_success(result, "analysis", 200);
    return decode_remote_report(result->body);
}

BuildReport HttpAnalysisClient::get_report(const std::string& id) {
    require_id(id);
    httplib::Client client(base_url_);
    configure_client(client);
    const auto result = client.Get("/reports/" + id);
    require_success(result, "analysis", 200, true);
    const auto report = decode_remote_report(result->body);
    if (report.submission_id != id) throw DependencyError("analysis", 502, "Analysis returned a different report");
    return report;
}

std::vector<BuildReport> HttpAnalysisClient::reports_for(const std::string& assignment_id) {
    require_assignment_id(assignment_id);
    httplib::Client client(base_url_);
    configure_client(client);
    const auto result = client.Get("/assignments/" + encode_segment(assignment_id) + "/reports");
    require_success(result, "analysis", 200);
    try {
        const auto values = Json::parse(result->body).at("reports");
        if (!values.is_array()) throw ValidationError("Expected an array of reports");
        std::vector<BuildReport> reports;
        for (const auto& value : values) {
            auto report = report_from_json(value);
            if (report.assignment_id != assignment_id) throw ValidationError("Incorrect report assignment");
            reports.push_back(std::move(report));
        }
        return reports;
    } catch (const std::exception&) {
        throw DependencyError("analysis", 502, "Analysis returned an invalid report list");
    }
}

}
