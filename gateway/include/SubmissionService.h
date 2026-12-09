#pragma once

#include "Repositories.h"
#include "ServicePorts.h"

#include <iosfwd>

namespace vyshbuild {

class SubmissionService final {
public:
    SubmissionService(ISubmissionRepository& submissions, IArtifactWriter& artifacts,
                      IAnalysisClient& analysis, std::ostream& diagnostics);
    /** Сохраняет этапы сценария; при сбое пытается записать failed и передаёт id попытки в исключении. */
    SubmissionResult submit(const SubmissionInput& input);
    /** Работает через собственный репозиторий, даже если Store или Analysis недоступен. */
    Submission get(const std::string& id) const;
    std::vector<Submission> for_assignment(const std::string& assignment_id) const;
private:
    /** Сбой записи failed не заменяет исходную причину: он отражается в state_saved исключения. */
    [[noreturn]] void fail(Submission& submission, const std::string& service, int status,
                           const std::string& diagnostic);

    ISubmissionRepository& submissions_;
    IArtifactWriter& artifacts_;
    IAnalysisClient& analysis_;
    std::ostream& diagnostics_;
};

}
