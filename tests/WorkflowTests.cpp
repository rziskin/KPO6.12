#include "FileRepositories.h"
#include "BuildService.h"
#include "SubmissionService.h"
#include "FileStorage.h"
#include "AppErrors.h"
#include "Utilities.h"
#include "TestSupport.h"

#include <sstream>
#include <barrier>
#include <future>

namespace {
using namespace vyshbuild;
using namespace test_support;

class LocalArtifacts final : public IArtifactWriter, public IArtifactReader {
public:
    /** Подменяет только HTTP-транспорт, оставляя настоящую файловую реализацию Store. */
    explicit LocalArtifacts(FileStorage& storage) : storage_(storage) {}
    std::string put(const std::string& content) override {
        ++writes;
        if (fail_write) throw DependencyError("store", 503, "Store offline");
        return storage_.save(content);
    }
    std::string get(const std::string& id) override {
        ++reads;
        try { return storage_.load(id); }
        catch (const FileNotFoundError&) { throw NotFoundError("Artifact not found"); }
    }
    bool fail_write = false;
    int writes = 0;
    int reads = 0;
private:
    FileStorage& storage_;
};

class LocalAnalysis final : public IAnalysisClient {
public:
    explicit LocalAnalysis(BuildService& service) : service_(service) {}
    BuildReport analyze(const AnalysisRequest& request) override {
        ++calls;
        if (unavailable) throw DependencyError("analysis", 503, "Analysis offline");
        return service_.analyze(request);
    }
    BuildReport get_report(const std::string& id) override { return service_.get_report(id); }
    std::vector<BuildReport> reports_for(const std::string& id) override { return service_.reports_for(id); }
    bool unavailable = false;
    int calls = 0;
private:
    BuildService& service_;
};

struct Fixture {
    TemporaryDirectory temporary;
    FileStorage storage;
    LocalArtifacts artifacts;
    FileSubmissionRepository submissions;
    FileReportRepository reports;
    CppMainAnalyzer analyzer;
    BuildService build;
    LocalAnalysis analysis;
    std::ostringstream diagnostics;
    SubmissionService gateway;

    /** Собирает реальные доменные объекты с отдельными папками и двумя подменами HTTP-транспорта. */
    Fixture() : storage(temporary.path() / "artifacts"), artifacts(storage),
        submissions(temporary.path() / "submissions"), reports(temporary.path() / "reports"),
        build(artifacts, reports, analyzer), analysis(build),
        gateway(submissions, artifacts, analysis, diagnostics) {}
};

SubmissionInput input(std::string content = "int main() { return 0; }") {
    return {"student-1", "dz3", "main.cpp", std::move(content)};
}

SubmissionProcessingError failed_submission(SubmissionService& service, const SubmissionInput& value) {
    try { service.submit(value); }
    catch (const SubmissionProcessingError& error) { return error; }
    throw std::runtime_error("Expected SubmissionProcessingError");
}

void successful_workflow() {
    Fixture f;
    const auto value = input();
    const auto result = f.gateway.submit(value);
    require(result.submission.status == SubmissionStatus::completed, "Submission not completed");
    require(result.report.passed && result.report.size_bytes == value.content.size(), "Incorrect report");
    require(result.report.rule == "cpp_main", "Unexpected analyzer rule");
    require(result.report.submission_id == result.submission.id, "Report linked incorrectly");
    require(f.storage.load(result.submission.artifact_id) == value.content, "Artifact changed");
    require(f.submissions.get(result.submission.id).status == SubmissionStatus::completed, "State not persisted");
    require(f.reports.get(result.submission.id).passed, "Report not persisted");
}

void empty_file_completes_with_failed_check() {
    Fixture f;
    const auto result = f.gateway.submit(input(""));
    require(result.submission.status == SubmissionStatus::completed, "Empty file is not a service error");
    require(!result.report.passed && result.report.size_bytes == 0, "Empty file must fail the heuristic");
}

void missing_main_completes_with_failed_check() {
    Fixture f;
    const auto result = f.gateway.submit(input("int helper() { return 1; }"));
    require(result.submission.status == SubmissionStatus::completed, "Missing main is not a service error");
    require(!result.report.passed && result.report.rule == "cpp_main", "Missing main passed the check");
    require(!f.reports.get(result.submission.id).passed, "Negative result was not persisted");
}

void repeated_attempts_are_independent() {
    Fixture f;
    const auto first = f.gateway.submit(input());
    const auto second = f.gateway.submit(input());
    require(first.submission.id != second.submission.id, "Attempt id was reused");
    require(first.submission.artifact_id != second.submission.artifact_id, "Artifact id was reused");
    require(f.gateway.for_assignment("dz3").size() == 2, "History is incomplete");
    require(f.build.reports_for("dz3").size() == 2, "Reports are incomplete");
}

void store_failure_is_recorded() {
    Fixture f;
    f.artifacts.fail_write = true;
    const auto error = failed_submission(f.gateway, input());
    const auto saved = f.gateway.get(error.submission_id());
    require(error.status() == 503 && error.service() == "store" && error.state_saved(), "Wrong failure details");
    require(saved.status == SubmissionStatus::failed && saved.artifact_id.empty(), "Incorrect failed state");
    require(f.analysis.calls == 0, "Analysis called without an artifact");
}

void analysis_failure_keeps_artifact() {
    Fixture f;
    f.analysis.unavailable = true;
    const auto error = failed_submission(f.gateway, input("preserved"));
    const auto saved = f.gateway.get(error.submission_id());
    require(error.status() == 503 && error.service() == "analysis", "Wrong dependency");
    require(saved.status == SubmissionStatus::failed && is_id(saved.artifact_id), "Artifact link was lost");
    require(f.storage.load(saved.artifact_id) == "preserved", "Artifact was removed");
    require_throws<NotFoundError>([&] { f.reports.get(saved.id); }, "Failed analysis must not invent a report");
}

void invalid_input_has_no_side_effects() {
    Fixture f;
    auto value = input();
    value.student_id = " ";
    require_throws<ValidationError>([&] { f.gateway.submit(value); }, "Blank student accepted");
    value = input();
    value.assignment_id = "a/b";
    require_throws<ValidationError>([&] { f.gateway.submit(value); }, "Path-like assignment accepted");
    value = input(std::string(max_file_size + 1, 'x'));
    require_throws<ValidationError>([&] { f.gateway.submit(value); }, "Oversize file accepted");
    require(f.artifacts.writes == 0 && f.gateway.for_assignment("dz3").empty(), "Invalid input caused side effects");
}

void repositories_survive_restart() {
    Fixture f;
    auto value = input();
    value.student_id = "Иван \"Тест\"";
    const auto result = f.gateway.submit(value);
    FileSubmissionRepository submissions(f.temporary.path() / "submissions");
    FileReportRepository reports(f.temporary.path() / "reports");
    require(submissions.get(result.submission.id).student_id == value.student_id, "Quoted UTF-8 metadata changed");
    require(reports.get(result.submission.id).passed, "Persisted report missing");
}

void analysis_request_is_idempotent() {
    Fixture f;
    const auto result = f.gateway.submit(input());
    const int reads = f.artifacts.reads;
    const auto& s = result.submission;
    const auto repeated = f.build.analyze({s.id, s.student_id, s.assignment_id, s.artifact_id});
    require(repeated.created_at == result.report.created_at, "Existing report was replaced");
    require(f.artifacts.reads == reads, "Cached report caused another Store read");
    require(f.build.reports_for("dz3").size() == 1, "Duplicate report created");
}

void analysis_id_conflict() {
    Fixture f;
    const auto result = f.gateway.submit(input());
    const auto& s = result.submission;
    require_throws<ConflictError>([&] {
        f.build.analyze({s.id, "other-student", s.assignment_id, s.artifact_id});
    }, "Conflicting analysis request accepted");
}

void assignment_filtering() {
    Fixture f;
    f.gateway.submit(input());
    auto other = input();
    other.assignment_id = "dz4";
    f.gateway.submit(other);
    require(f.gateway.for_assignment("dz3").size() == 1, "Other submission leaked");
    require(f.build.reports_for("dz4").size() == 1, "Other report leaked");
    require(f.build.reports_for("unknown").empty(), "Unknown assignment must have no reports");
}

void corrupt_report_is_rejected() {
    Fixture f;
    const auto result = f.gateway.submit(input());
    write_fixture(f.temporary.path() / "reports" / (result.submission.id + ".record"), "broken record");
    require_throws<PersistenceError>([&] { f.build.get_report(result.submission.id); }, "Corrupt record accepted");
}

class FailingUpdates final : public ISubmissionRepository {
public:
    explicit FailingUpdates(ISubmissionRepository& inner) : inner_(inner) {}
    void create(const Submission& value) override { inner_.create(value); }
    void update(const Submission&) override { throw PersistenceError("Disk is full"); }
    Submission get(const std::string& id) const override { return inner_.get(id); }
    std::vector<Submission> for_assignment(const std::string& id) const override { return inner_.for_assignment(id); }
private:
    ISubmissionRepository& inner_;
};

void failed_state_update_is_reported() {
    Fixture f;
    FailingUpdates repository(f.submissions);
    SubmissionService service(repository, f.artifacts, f.analysis, f.diagnostics);
    const auto error = failed_submission(service, input());
    require(error.status() == 500 && !error.state_saved(), "Failed state update was hidden");
    require(f.submissions.get(error.submission_id()).status == SubmissionStatus::received, "Initial record was lost");
}

void error_json_escaping() {
    require(json_string(std::string("a\"\\\n\0", 5)) == "\"a\\\"\\\\\\u000a\\u0000\"", "Invalid JSON escaping");
}

void renamed_records_are_rejected() {
    Fixture f;
    const auto result = f.gateway.submit(input());
    const auto other_id = new_id();
    for (const auto& folder : {"submissions", "reports"}) {
        const auto root = f.temporary.path() / folder;
        std::filesystem::rename(root / (result.submission.id + ".record"), root / (other_id + ".record"));
    }
    require_throws<PersistenceError>([&] { f.submissions.get(other_id); }, "Renamed submission accepted");
    require_throws<PersistenceError>([&] { f.submissions.for_assignment("dz3"); }, "Corrupt submission listed");
    require_throws<PersistenceError>([&] { f.reports.get(other_id); }, "Renamed report accepted");
    require_throws<PersistenceError>([&] { f.reports.for_assignment("dz3"); }, "Corrupt report listed");
}

void oversized_record_does_not_replace_data() {
    TemporaryDirectory directory;
    RecordStore records(directory.path());
    const auto id = new_id();
    records.create(id, "original");
    const std::string large(64 * 1024 + 1, 'x');
    require_throws<PersistenceError>([&] { records.update(id, large); }, "Oversize update accepted");
    require_throws<PersistenceError>([&] { records.create(new_id(), large); }, "Oversize create accepted");
    require(records.get(id) == "original" && records.all().size() == 1, "Failed write changed data");
}

class ConcurrentReader final : public IArtifactReader {
public:
    /** Синхронизирует два запроса после проверки кеша и до конкурирующей записи отчёта. */
    std::string get(const std::string&) override {
        ready_.arrive_and_wait();
        return "int main() {}";
    }
private:
    std::barrier<> ready_{2};
};

void concurrent_analysis_is_idempotent() {
    TemporaryDirectory directory;
    FileReportRepository reports(directory.path());
    ConcurrentReader reader;
    CppMainAnalyzer analyzer;
    BuildService service(reader, reports, analyzer);
    const AnalysisRequest request{new_id(), "student", "dz3", new_id()};
    auto first = std::async(std::launch::async, [&] { return service.analyze(request); });
    auto second = std::async(std::launch::async, [&] { return service.analyze(request); });
    const auto a = first.get();
    const auto b = second.get();
    require(a.created_at == b.created_at && a.submission_id == b.submission_id, "Concurrent reports diverged");
    require(reports.for_assignment("dz3").size() == 1, "Concurrent analysis created duplicates");
}

class MinimumSizeAnalyzer final : public IArtifactAnalyzer {
public:
    CheckResult check(const std::string& content) const override {
        return {content.size() >= 10, "minimum_size", "At least ten bytes are required"};
    }
};

void analyzer_strategy_is_replaceable() {
    Fixture f;
    MinimumSizeAnalyzer analyzer;
    BuildService service(f.artifacts, f.reports, analyzer);
    const auto short_id = f.storage.save("short");
    const auto long_id = f.storage.save("long enough content");
    const auto short_report = service.analyze({new_id(), "student", "dz3", short_id});
    const auto long_report = service.analyze({new_id(), "student", "dz3", long_id});
    require(!short_report.passed && long_report.passed, "Injected strategy was ignored");
    require(short_report.rule == "minimum_size", "Rule metadata was lost");
}

}

int main() {
    return test_support::run_tests({
        {"successful_workflow", successful_workflow},
        {"empty_file_completes_with_failed_check", empty_file_completes_with_failed_check},
        {"missing_main_completes_with_failed_check", missing_main_completes_with_failed_check},
        {"repeated_attempts_are_independent", repeated_attempts_are_independent},
        {"store_failure_is_recorded", store_failure_is_recorded},
        {"analysis_failure_keeps_artifact", analysis_failure_keeps_artifact},
        {"invalid_input_has_no_side_effects", invalid_input_has_no_side_effects},
        {"repositories_survive_restart", repositories_survive_restart},
        {"analysis_request_is_idempotent", analysis_request_is_idempotent},
        {"analysis_id_conflict", analysis_id_conflict},
        {"assignment_filtering", assignment_filtering},
        {"corrupt_report_is_rejected", corrupt_report_is_rejected},
        {"failed_state_update_is_reported", failed_state_update_is_reported},
        {"error_json_escaping", error_json_escaping},
        {"renamed_records_are_rejected", renamed_records_are_rejected},
        {"oversized_record_does_not_replace_data", oversized_record_does_not_replace_data},
        {"concurrent_analysis_is_idempotent", concurrent_analysis_is_idempotent},
        {"analyzer_strategy_is_replaceable", analyzer_strategy_is_replaceable}
    });
}
