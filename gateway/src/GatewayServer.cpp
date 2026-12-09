#include "GatewayServer.h"
#include "AppErrors.h"
#include "HttpErrors.h"
#include "JsonCodec.h"
#include "Utilities.h"
#include "WebSupport.h"

namespace vyshbuild {
namespace {

/** Отклоняет дубли обязательных полей и невалидный UTF-8 в метаданных. */
SubmissionInput submission_input(const httplib::Request& request) {
    if (!request.is_multipart_form_data() || !request.form.has_file("file")) throw MissingFileError();
    if (!request.form.has_field("student_id") || !request.form.has_field("assignment_id") ||
        request.form.get_field_count("student_id") != 1 || request.form.get_field_count("assignment_id") != 1 ||
        request.form.get_file_count("file") != 1) {
        throw ValidationError("Send exactly one student_id, assignment_id and file");
    }
    const auto& file = request.form.get_file("file");
    SubmissionInput input{request.form.get_field("student_id"), request.form.get_field("assignment_id"),
                          file.filename, file.content};
    try {
        static_cast<void>(Json({input.student_id, input.assignment_id, input.filename}).dump());
    } catch (const Json::exception&) {
        throw ValidationError("Metadata must use valid UTF-8");
    }
    return input;
}

}

GatewayServer::GatewayServer(SubmissionService& submissions, ReportService& reports, IArtifactReader& artifacts,
                             std::ostream& diagnostics)
    : submissions_(submissions), reports_(reports), artifacts_(artifacts) {
    configure_web_server(server_, diagnostics);
    register_health(server_);
    configure_api();
}

void GatewayServer::configure_api() {
    server_.Post("/submissions", [this](const httplib::Request& request, httplib::Response& response) {
        const auto result = submissions_.submit(submission_input(request));
        response.set_header("Location", "/submissions/" + result.submission.id);
        respond_json(response, {{"submission", to_json_value(result.submission)},
                                {"report", to_json_value(result.report)}}, 201);
    });
    server_.Get(R"(/submissions/([^/]+))", [this](const httplib::Request& request, httplib::Response& response) {
        respond_json(response, to_json_value(submissions_.get(route_parameter(request))));
    });
    server_.Get(R"(/submissions/([^/]+)/report)", [this](const httplib::Request& request, httplib::Response& response) {
        respond_json(response, to_json_value(reports_.get(route_parameter(request))));
    });
    server_.Get(R"(/artifacts/([^/]+))", [this](const httplib::Request& request, httplib::Response& response) {
        const auto id = route_parameter(request);
        require_id(id);
        const auto content = artifacts_.get(id);
        response.set_header("Content-Disposition", "attachment; filename=\"" + id + ".bin\"");
        response.set_content(content, "application/octet-stream");
    });
    server_.Get(R"(/assignments/([^/]+)/submissions)", [this](const httplib::Request& request, httplib::Response& response) {
        const auto assignment = route_parameter(request);
        auto values = Json::array();
        for (const auto& submission : submissions_.for_assignment(assignment)) values.push_back(to_json_value(submission));
        respond_json(response, {{"assignment_id", assignment}, {"submissions", values}});
    });
    server_.Get(R"(/assignments/([^/]+)/reports)", [this](const httplib::Request& request, httplib::Response& response) {
        respond_json(response, to_json_value(reports_.for_assignment(route_parameter(request))));
    });
}

void GatewayServer::run(const std::string& host, int port) {
    if (!server_.listen(host, port)) throw std::runtime_error("Cannot start Gateway HTTP server");
}

}
