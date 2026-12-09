#include "BuildService.h"
#include "AppErrors.h"
#include "Utilities.h"

namespace vyshbuild {
namespace {

BuildReport matching_report(const BuildReport& report, const AnalysisRequest& request) {
    if (report.student_id != request.student_id || report.assignment_id != request.assignment_id ||
        report.artifact_id != request.artifact_id) {
        throw ConflictError("Submission id already belongs to a different analysis request");
    }
    return report;
}

}

BuildService::BuildService(IArtifactReader& artifacts, IReportRepository& reports, const IArtifactAnalyzer& analyzer)
    : artifacts_(artifacts), reports_(reports), analyzer_(analyzer) {}

BuildReport BuildService::analyze(const AnalysisRequest& request) {
    require_id(request.submission_id);
    require_id(request.artifact_id);
    require_label(request.student_id, "student_id");
    require_assignment_id(request.assignment_id);
    try {
        return matching_report(reports_.get(request.submission_id), request);
    } catch (const NotFoundError&) {
    }
    const std::string content = artifacts_.get(request.artifact_id);
    if (content.size() > max_file_size) throw ValidationError("Artifact exceeds 10 MiB");
    const auto checked = analyzer_.check(content);
    BuildReport report{request.submission_id, request.student_id, request.assignment_id,
                       request.artifact_id, utc_now(), checked.passed, content.size(),
                       checked.rule, checked.details};
    try {
        reports_.create(report);
    } catch (const ConflictError&) {
        return matching_report(reports_.get(request.submission_id), request);
    }
    return report;
}

BuildReport BuildService::get_report(const std::string& id) const {
    require_id(id);
    return reports_.get(id);
}

std::vector<BuildReport> BuildService::reports_for(const std::string& assignment_id) const {
    require_assignment_id(assignment_id);
    return reports_.for_assignment(assignment_id);
}

}
