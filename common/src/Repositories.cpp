#include "FileRepositories.h"
#include "Repositories.h"
#include "AppErrors.h"
#include "Utilities.h"

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <tuple>
#include <utility>

namespace vyshbuild {
namespace {

std::string encode_submission(const Submission& value) {
    std::ostringstream out;
    out << "SUBMISSION_V1\n" << std::quoted(value.id) << '\n'
        << std::quoted(value.student_id) << '\n' << std::quoted(value.assignment_id) << '\n'
        << std::quoted(value.artifact_id) << '\n' << std::quoted(value.filename) << '\n'
        << std::quoted(value.created_at) << '\n' << std::quoted(status_name(value.status)) << '\n'
        << std::quoted(value.error) << '\n';
    return out.str();
}

Submission decode_submission(const std::string& content) {
    std::istringstream input(content);
    std::string version;
    std::string status;
    Submission value;
    if (!(input >> version >> std::quoted(value.id) >> std::quoted(value.student_id)
          >> std::quoted(value.assignment_id) >> std::quoted(value.artifact_id)
          >> std::quoted(value.filename) >> std::quoted(value.created_at)
          >> std::quoted(status) >> std::quoted(value.error)) || version != "SUBMISSION_V1") {
        throw PersistenceError("Invalid submission record");
    }
    input >> std::ws;
    if (!input.eof() || !is_id(value.id) || (!value.artifact_id.empty() && !is_id(value.artifact_id))) {
        throw PersistenceError("Corrupt submission record");
    }
    value.status = parse_status(status);
    return value;
}

std::string encode_report(const BuildReport& value) {
    std::ostringstream out;
    out << "REPORT_V1\n" << std::quoted(value.submission_id) << '\n'
        << std::quoted(value.student_id) << '\n' << std::quoted(value.assignment_id) << '\n'
        << std::quoted(value.artifact_id) << '\n' << std::quoted(value.created_at) << '\n'
        << value.passed << ' ' << value.size_bytes << '\n'
        << std::quoted(value.rule) << '\n' << std::quoted(value.details) << '\n';
    return out.str();
}

BuildReport decode_report(const std::string& content) {
    std::istringstream input(content);
    std::string version;
    BuildReport value;
    if (!(input >> version >> std::quoted(value.submission_id) >> std::quoted(value.student_id)
          >> std::quoted(value.assignment_id) >> std::quoted(value.artifact_id)
          >> std::quoted(value.created_at) >> value.passed >> value.size_bytes
          >> std::quoted(value.rule) >> std::quoted(value.details)) || version != "REPORT_V1") {
        throw PersistenceError("Invalid report record");
    }
    input >> std::ws;
    if (!input.eof() || !is_id(value.submission_id) || !is_id(value.artifact_id) || value.size_bytes > max_file_size) {
        throw PersistenceError("Corrupt report record");
    }
    return value;
}

}

FileSubmissionRepository::FileSubmissionRepository(std::filesystem::path root) : records_(std::move(root)) {}

void FileSubmissionRepository::create(const Submission& submission) {
    records_.create(submission.id, encode_submission(submission));
}

void FileSubmissionRepository::update(const Submission& submission) {
    records_.update(submission.id, encode_submission(submission));
}

Submission FileSubmissionRepository::get(const std::string& id) const {
    auto result = decode_submission(records_.get(id));
    if (result.id != id) throw PersistenceError("Submission id does not match record filename");
    return result;
}

std::vector<Submission> FileSubmissionRepository::for_assignment(const std::string& assignment_id) const {
    require_assignment_id(assignment_id);
    std::vector<Submission> result;
    for (const auto& record : records_.all()) {
        auto value = decode_submission(record.content);
        if (value.id != record.id) throw PersistenceError("Submission id does not match record filename");
        if (value.assignment_id == assignment_id) result.push_back(std::move(value));
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return std::tie(a.created_at, a.id) < std::tie(b.created_at, b.id);
    });
    return result;
}

FileReportRepository::FileReportRepository(std::filesystem::path root) : records_(std::move(root)) {}

void FileReportRepository::create(const BuildReport& report) {
    records_.create(report.submission_id, encode_report(report));
}

BuildReport FileReportRepository::get(const std::string& id) const {
    auto result = decode_report(records_.get(id));
    if (result.submission_id != id) throw PersistenceError("Report id does not match record filename");
    return result;
}

std::vector<BuildReport> FileReportRepository::for_assignment(const std::string& assignment_id) const {
    require_assignment_id(assignment_id);
    std::vector<BuildReport> result;
    for (const auto& record : records_.all()) {
        auto value = decode_report(record.content);
        if (value.submission_id != record.id) throw PersistenceError("Report id does not match record filename");
        if (value.assignment_id == assignment_id) result.push_back(std::move(value));
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return std::tie(a.created_at, a.submission_id) < std::tie(b.created_at, b.submission_id);
    });
    return result;
}

}
