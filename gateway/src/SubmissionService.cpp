#include "SubmissionService.h"
#include "AppErrors.h"
#include "Utilities.h"

#include <ostream>
#include <syncstream>

namespace vyshbuild {

SubmissionService::SubmissionService(ISubmissionRepository& submissions, IArtifactWriter& artifacts,
                                     IAnalysisClient& analysis, std::ostream& diagnostics)
    : submissions_(submissions), artifacts_(artifacts), analysis_(analysis), diagnostics_(diagnostics) {}

SubmissionResult SubmissionService::submit(const SubmissionInput& input) {
    require_label(input.student_id, "student_id");
    require_assignment_id(input.assignment_id);
    require_label(input.filename, "filename", 255);
    if (input.content.size() > max_file_size) throw ValidationError("File exceeds 10 MiB");
    Submission submission{new_id(), input.student_id, input.assignment_id, "", input.filename,
                          utc_now(), SubmissionStatus::received, ""};
    submissions_.create(submission);
    try {
        submission.artifact_id = artifacts_.put(input.content);
        require_id(submission.artifact_id);
        submission.status = SubmissionStatus::stored;
        submissions_.update(submission);
        const auto report = analysis_.analyze({submission.id, submission.student_id,
                                               submission.assignment_id, submission.artifact_id});
        if (report.submission_id != submission.id || report.artifact_id != submission.artifact_id ||
            report.assignment_id != submission.assignment_id || report.student_id != submission.student_id) {
            throw DependencyError("analysis", 502, "Analysis returned a report for another submission");
        }
        submission.status = SubmissionStatus::completed;
        submissions_.update(submission);
        return {submission, report};
    } catch (const DependencyError& error) {
        fail(submission, error.service(), error.status(), error.what());
    } catch (const std::exception& error) {
        fail(submission, "gateway", 500, error.what());
    }
}

void SubmissionService::fail(Submission& submission, const std::string& service, int status,
                              const std::string& diagnostic) {
    bool state_saved = false;
    try {
        std::osyncstream(diagnostics_) << "Submission " << submission.id << " failed: " << diagnostic << '\n';
    } catch (...) {
    }
    try {
        submission.status = SubmissionStatus::failed;
        submission.error = "Processing failed at " + service + ". Submit a new attempt after recovery.";
        submissions_.update(submission);
        state_saved = true;
    } catch (...) {
    }
    throw SubmissionProcessingError(submission.id, service, status, state_saved);
}

Submission SubmissionService::get(const std::string& id) const {
    require_id(id);
    return submissions_.get(id);
}

std::vector<Submission> SubmissionService::for_assignment(const std::string& assignment_id) const {
    require_assignment_id(assignment_id);
    return submissions_.for_assignment(assignment_id);
}

}
