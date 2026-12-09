#include "AnalysisServer.h"
#include "AppErrors.h"
#include "JsonCodec.h"
#include "WebSupport.h"

namespace vyshbuild {

AnalysisServer::AnalysisServer(BuildService& service, std::ostream& diagnostics) : service_(service) {
    configure_web_server(server_, diagnostics);
    register_health(server_);
    server_.Post("/analyze", [this](const httplib::Request& request, httplib::Response& response) {
        AnalysisRequest input;
        try {
            input = analysis_request_from_json(Json::parse(request.body));
        } catch (const Json::exception&) {
            throw ValidationError("Expected a JSON object with submission_id, student_id, assignment_id and artifact_id");
        }
        respond_json(response, to_json_value(service_.analyze(input)));
    });
    server_.Get(R"(/reports/([^/]+))", [this](const httplib::Request& request, httplib::Response& response) {
        respond_json(response, to_json_value(service_.get_report(route_parameter(request))));
    });
    server_.Get(R"(/assignments/([^/]+)/reports)", [this](const httplib::Request& request, httplib::Response& response) {
        const auto assignment = route_parameter(request);
        auto reports = Json::array();
        for (const auto& report : service_.reports_for(assignment)) reports.push_back(to_json_value(report));
        respond_json(response, {{"assignment_id", assignment}, {"reports", reports}});
    });
}

void AnalysisServer::run(const std::string& host, int port) {
    if (!server_.listen(host, port)) throw std::runtime_error("Cannot start Analysis HTTP server");
}

}
