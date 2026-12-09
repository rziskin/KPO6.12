#pragma once

#include "Repositories.h"
#include "ServicePorts.h"

namespace vyshbuild {

struct CheckResult {
    bool passed;
    std::string rule;
    std::string details;
};

class IArtifactAnalyzer {
public:
    virtual ~IArtifactAnalyzer() = default;
    /** Проверка не должна запускать пользовательский код. */
    virtual CheckResult check(const std::string& content) const = 0;
};

class CppMainAnalyzer final : public IArtifactAnalyzer {
public:
    CheckResult check(const std::string& content) const override;
};

class BuildService final {
public:
    BuildService(IArtifactReader& artifacts, IReportRepository& reports, const IArtifactAnalyzer& analyzer);
    /**
     * Повторный запрос с тем же id и метаданными возвращает сохранённый отчёт.
     * При конкурирующем создании возвращается отчёт, который первым попал в репозиторий.
     */
    BuildReport analyze(const AnalysisRequest& request);
    BuildReport get_report(const std::string& submission_id) const;
    std::vector<BuildReport> reports_for(const std::string& assignment_id) const;
private:
    IArtifactReader& artifacts_;
    IReportRepository& reports_;
    const IArtifactAnalyzer& analyzer_;
};

}
