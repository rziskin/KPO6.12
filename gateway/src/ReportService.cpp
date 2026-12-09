#include "ReportService.h"
#include "AppErrors.h"
#include "Utilities.h"

#include <map>
#include <utility>

namespace vyshbuild {
namespace {

void require_matching_report(const BuildReport& report, const Submission& submission) {
    if (report.submission_id != submission.id || report.student_id != submission.student_id ||
        report.assignment_id != submission.assignment_id || report.artifact_id != submission.artifact_id) {
        throw DependencyError("analysis", 502, "Report does not match submission metadata");
    }
}

}

ReportService::ReportService(const ISubmissionRepository& submissions, IAnalysisClient& analysis)
    : submissions_(submissions), analysis_(analysis) {}

BuildReport ReportService::get(const std::string& submission_id) const {
    require_id(submission_id);
    const auto submission = submissions_.get(submission_id);
    try {
        const auto report = analysis_.get_report(submission_id);
        require_matching_report(report, submission);
        return report;
    } catch (const NotFoundError&) {
        if (submission.status == SubmissionStatus::completed) {
            throw DependencyError("analysis", 502, "Completed submission has no report");
        }
        throw;
    }
}

AssignmentReport ReportService::for_assignment(const std::string& assignment_id) const {
    require_assignment_id(assignment_id);
    const auto submissions = submissions_.for_assignment(assignment_id);
    const auto reports = analysis_.reports_for(assignment_id);
    std::map<std::string, BuildReport> by_id;
    for (const auto& report : reports) {
        if (report.assignment_id != assignment_id || !by_id.emplace(report.submission_id, report).second) {
            throw DependencyError("analysis", 502, "Invalid assignment or duplicate report id");
        }
    }
    AssignmentReport result{assignment_id, {}, {}};
    result.summary.total = submissions.size();
    result.results.reserve(submissions.size());
    for (const auto& submission : submissions) {
        SubmissionReport row{submission, std::nullopt};
        if (const auto found = by_id.find(submission.id); found != by_id.end()) {
            require_matching_report(found->second, submission);
            row.report = found->second;
        }
        switch (submission.status) {
            case SubmissionStatus::failed:
                ++result.summary.errors;
                break;
            case SubmissionStatus::completed:
                if (!row.report) throw DependencyError("analysis", 502, "Completed submission has no report");
                if (row.report->passed) ++result.summary.passed;
                else ++result.summary.failed;
                break;
            case SubmissionStatus::received:
            case SubmissionStatus::stored:
                ++result.summary.processing;
                break;
        }
        result.results.push_back(std::move(row));
    }
    return result;
}

}
