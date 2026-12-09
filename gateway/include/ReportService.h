#pragma once

#include "Repositories.h"
#include "ServicePorts.h"

namespace vyshbuild {

class ReportService final {
public:
    ReportService(const ISubmissionRepository& submissions, IAnalysisClient& analysis);
    /** Чужой отчёт или отсутствие отчёта завершённой сдачи приводит к DependencyError. */
    BuildReport get(const std::string& submission_id) const;
    /** Технический сбой относится к errors, даже если Analysis успел сохранить отчёт. */
    AssignmentReport for_assignment(const std::string& assignment_id) const;
private:
    const ISubmissionRepository& submissions_;
    IAnalysisClient& analysis_;
};

}
