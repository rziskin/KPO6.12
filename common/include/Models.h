#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace vyshbuild {

inline constexpr std::size_t max_file_size = 10 * 1024 * 1024;
inline constexpr std::size_t max_request_size = max_file_size + 64 * 1024;

enum class SubmissionStatus { received, stored, completed, failed };

struct Submission {
    std::string id;
    std::string student_id;
    std::string assignment_id;
    std::string artifact_id;
    std::string filename;
    std::string created_at;
    SubmissionStatus status = SubmissionStatus::received;
    std::string error;
};

struct AnalysisRequest {
    std::string submission_id;
    std::string student_id;
    std::string assignment_id;
    std::string artifact_id;
};

struct BuildReport {
    std::string submission_id;
    std::string student_id;
    std::string assignment_id;
    std::string artifact_id;
    std::string created_at;
    bool passed = false;
    std::size_t size_bytes = 0;
    std::string rule = "cpp_main";
    std::string details;
};

struct SubmissionInput {
    std::string student_id;
    std::string assignment_id;
    std::string filename;
    std::string content;
};

struct SubmissionResult {
    Submission submission;
    BuildReport report;
};

struct ReportSummary {
    std::size_t total = 0;
    std::size_t passed = 0;
    std::size_t failed = 0;
    std::size_t processing = 0;
    std::size_t errors = 0;
};

struct SubmissionReport {
    Submission submission;
    std::optional<BuildReport> report;
};

struct AssignmentReport {
    std::string assignment_id;
    ReportSummary summary;
    std::vector<SubmissionReport> results;
};

std::string status_name(SubmissionStatus status);

/** Неизвестный статус считается повреждением сохранённых данных. */
SubmissionStatus parse_status(const std::string& value);

}
