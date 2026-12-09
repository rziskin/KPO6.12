#include "JsonCodec.h"
#include "AppErrors.h"
#include "Utilities.h"

namespace vyshbuild {

Json to_json_value(const Submission& value) {
    return {{"id", value.id}, {"student_id", value.student_id}, {"assignment_id", value.assignment_id},
            {"artifact_id", value.artifact_id.empty() ? Json(nullptr) : Json(value.artifact_id)},
            {"filename", value.filename}, {"created_at", value.created_at},
            {"status", status_name(value.status)}, {"error", value.error.empty() ? Json(nullptr) : Json(value.error)}};
}

Json to_json_value(const BuildReport& value) {
    return {{"submission_id", value.submission_id}, {"student_id", value.student_id},
            {"assignment_id", value.assignment_id}, {"artifact_id", value.artifact_id},
            {"created_at", value.created_at}, {"status", "completed"}, {"passed", value.passed},
            {"size_bytes", value.size_bytes}, {"rule", value.rule}, {"details", value.details}};
}

Json to_json_value(const AnalysisRequest& value) {
    return {{"submission_id", value.submission_id}, {"student_id", value.student_id},
            {"assignment_id", value.assignment_id}, {"artifact_id", value.artifact_id}};
}

AnalysisRequest analysis_request_from_json(const Json& value) {
    AnalysisRequest result{value.at("submission_id").get<std::string>(), value.at("student_id").get<std::string>(),
                           value.at("assignment_id").get<std::string>(), value.at("artifact_id").get<std::string>()};
    require_id(result.submission_id);
    require_id(result.artifact_id);
    require_label(result.student_id, "student_id");
    require_assignment_id(result.assignment_id);
    return result;
}

Json to_json_value(const AssignmentReport& value) {
    auto rows = Json::array();
    for (const auto& row : value.results) {
        rows.push_back({{"submission", to_json_value(row.submission)},
                        {"report", row.report ? to_json_value(*row.report) : Json(nullptr)}});
    }
    const auto& summary = value.summary;
    return {{"assignment_id", value.assignment_id},
            {"summary", {{"total", summary.total}, {"passed", summary.passed}, {"failed", summary.failed},
                         {"processing", summary.processing}, {"errors", summary.errors}}},
            {"results", std::move(rows)}};
}

BuildReport report_from_json(const Json& value) {
    if (value.at("status") != "completed") throw ValidationError("Report is not completed");
    const auto& size = value.at("size_bytes");
    if (!size.is_number_integer() || size < 0 || size > max_file_size) {
        throw ValidationError("Invalid report size");
    }
    BuildReport report{value.at("submission_id").get<std::string>(), value.at("student_id").get<std::string>(),
                       value.at("assignment_id").get<std::string>(), value.at("artifact_id").get<std::string>(),
                       value.at("created_at").get<std::string>(), value.at("passed").get<bool>(),
                       value.at("size_bytes").get<std::size_t>(), value.at("rule").get<std::string>(),
                       value.at("details").get<std::string>()};
    require_id(report.submission_id);
    require_id(report.artifact_id);
    require_label(report.student_id, "student_id");
    require_assignment_id(report.assignment_id);
    return report;
}

}
