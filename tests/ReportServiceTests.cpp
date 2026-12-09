#include "AppErrors.h"
#include "FileRepositories.h"
#include "ReportService.h"
#include "TestSupport.h"
#include "Utilities.h"

namespace {

using namespace vyshbuild;
using namespace test_support;

class AnalysisStub final : public IAnalysisClient {
public:
    std::vector<BuildReport> reports;
    bool unavailable = false;
    int calls = 0;

    BuildReport analyze(const AnalysisRequest&) override { throw std::logic_error("Unexpected analyze call"); }
    /** Позволяет имитировать в том числе неверный ответ Analysis на запрос одного отчёта. */
    BuildReport get_report(const std::string&) override {
        check_available();
        if (reports.empty()) throw NotFoundError("Missing report");
        return reports.front();
    }
    std::vector<BuildReport> reports_for(const std::string&) override {
        check_available();
        return reports;
    }
private:
    void check_available() {
        ++calls;
        if (unavailable) throw DependencyError("analysis", 503, "Offline");
    }
};

struct Fixture {
    TemporaryDirectory directory;
    FileSubmissionRepository submissions{directory.path()};
    AnalysisStub analysis;
    ReportService service{submissions, analysis};

    Submission add(SubmissionStatus status) {
        Submission value{new_id(), "student", "dz3", status == SubmissionStatus::received ? "" : new_id(),
                         "main.cpp", utc_now(), status, status == SubmissionStatus::failed ? "failed" : ""};
        submissions.create(value);
        return value;
    }
};

BuildReport report_for(const Submission& submission, bool passed = true) {
    return {submission.id, submission.student_id, submission.assignment_id, submission.artifact_id,
            utc_now(), passed, passed ? 1u : 0u, "cpp_main", "check result"};
}

/** Проверяет все состояния, включая наличие отчёта у технически неуспешной попытки. */
void summary_counts() {
    Fixture f;
    const auto passed = f.add(SubmissionStatus::completed);
    const auto failed = f.add(SubmissionStatus::completed);
    const auto error = f.add(SubmissionStatus::failed);
    f.add(SubmissionStatus::received);
    f.add(SubmissionStatus::stored);
    f.analysis.reports = {report_for(passed), report_for(failed, false), report_for(error)};
    const auto result = f.service.for_assignment("dz3");
    const auto& s = result.summary;
    require(s.total == 5 && s.passed == 1 && s.failed == 1 && s.errors == 1 && s.processing == 2,
            "Summary conflates build results and processing states");
    require(result.results.size() == s.total && result.assignment_id == "dz3", "Missing summary rows");
    require(s.total == s.passed + s.failed + s.errors + s.processing, "Summary counts do not add up");
}

void empty_assignment() {
    Fixture f;
    const auto result = f.service.for_assignment("unknown");
    require(result.summary.total == 0 && result.results.empty(), "Unknown assignment must be empty");
}

void missing_completed_report() {
    Fixture f;
    const auto submission = f.add(SubmissionStatus::completed);
    for (bool summary : {false, true}) {
        try {
            if (summary) f.service.for_assignment("dz3");
            else f.service.get(submission.id);
            throw std::runtime_error("Missing completed report was accepted");
        } catch (const DependencyError& error) {
            require(error.status() == 502 && error.service() == "analysis", "Wrong missing-report error");
        }
    }
}

void invalid_report_list() {
    Fixture f;
    const auto report = report_for(f.add(SubmissionStatus::completed));
    f.analysis.reports = {report, report};
    require_throws<DependencyError>([&] { f.service.for_assignment("dz3"); }, "Duplicate reports accepted");
    f.analysis.reports = {report};
    f.analysis.reports.front().assignment_id = "dz4";
    require_throws<DependencyError>([&] { f.service.for_assignment("dz3"); }, "Other assignment accepted");
}

void report_identity_mismatch() {
    Fixture f;
    const auto submission = f.add(SubmissionStatus::completed);
    for (int field = 0; field < 4; ++field) {
        auto report = report_for(submission);
        if (field == 0) report.submission_id = new_id();
        if (field == 1) report.student_id = "another";
        if (field == 2) report.assignment_id = "dz4";
        if (field == 3) report.artifact_id = new_id();
        f.analysis.reports = {report};
        require_throws<DependencyError>([&] { f.service.get(submission.id); }, "Unrelated report accepted");
        require_throws<DependencyError>([&] { f.service.for_assignment("dz3"); }, "Unrelated report in summary");
    }
}

void analysis_unavailable() {
    Fixture f;
    const auto submission = f.add(SubmissionStatus::completed);
    f.analysis.unavailable = true;
    require_throws<DependencyError>([&] { f.service.get(submission.id); }, "Offline report lookup succeeded");
    require_throws<DependencyError>([&] { f.service.for_assignment("dz3"); }, "Offline summary succeeded");
    require(f.submissions.for_assignment("dz3").size() == 1, "History was lost");
}

void invalid_queries_have_no_remote_calls() {
    Fixture f;
    require_throws<NotFoundError>([&] { f.service.get(new_id()); }, "Unknown submission accepted");
    require_throws<ValidationError>([&] { f.service.for_assignment("a/b"); }, "Invalid assignment accepted");
    require(f.analysis.calls == 0, "Invalid query caused remote requests");
}

void pending_report_is_not_found() {
    Fixture f;
    const auto submission = f.add(SubmissionStatus::stored);
    require_throws<NotFoundError>([&] { f.service.get(submission.id); }, "Pending report must be missing");
}

}

int main() {
    return run_tests({
        {"summary_counts", summary_counts}, {"empty_assignment", empty_assignment},
        {"missing_completed_report", missing_completed_report}, {"invalid_report_list", invalid_report_list},
        {"report_identity_mismatch", report_identity_mismatch}, {"analysis_unavailable", analysis_unavailable},
        {"invalid_queries_have_no_remote_calls", invalid_queries_have_no_remote_calls},
        {"pending_report_is_not_found", pending_report_is_not_found}
    });
}
