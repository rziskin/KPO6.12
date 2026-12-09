#include "WebSupport.h"
#include "HttpErrors.h"
#include "AppErrors.h"

#include <httplib.h>

namespace vyshbuild {

std::string route_parameter(const httplib::Request& request) {
    const auto value = request.matches[1].str();
    try {
        static_cast<void>(Json(value).dump());
    } catch (const Json::exception&) {
        throw ValidationError("Path parameter must use valid UTF-8");
    }
    return value;
}

void respond_json(httplib::Response& response, const Json& value, int status) {
    response.status = status;
    response.set_header("Cache-Control", "no-store");
    response.set_header("X-Content-Type-Options", "nosniff");
    response.set_content(value.dump(), "application/json; charset=utf-8");
}

void register_health(httplib::Server& server) {
    server.Get("/health", [](const httplib::Request&, httplib::Response& response) {
        respond_json(response, {{"status", "ok"}});
    });
}

void configure_web_server(httplib::Server& server, std::ostream& diagnostics) {
    server.set_payload_max_length(max_request_size);
    server.set_read_timeout(20, 0);
    server.set_write_timeout(20, 0);
    server.set_exception_handler([&diagnostics](const httplib::Request&, httplib::Response& response,
                                               std::exception_ptr error) {
        const auto mapped = map_exception(error, diagnostics);
        response.status = mapped.status;
        response.set_header("Cache-Control", "no-store");
        response.set_content(mapped.body, "application/json; charset=utf-8");
    });
    server.set_error_handler([](const httplib::Request&, httplib::Response& response) {
        if (response.body.empty()) {
            const std::string message = response.status == 413 ? "Request exceeds the upload limit" :
                response.status == 404 ? "Route not found" : "Invalid HTTP request";
            respond_json(response, {{"error", "http_error"}, {"message", message}}, response.status);
        }
    });
}

}
