#pragma once

#include "Repositories.h"
#include "RecordStore.h"

namespace vyshbuild {

class FileSubmissionRepository final : public ISubmissionRepository {
public:
    explicit FileSubmissionRepository(std::filesystem::path root);
    void create(const Submission& submission) override;
    void update(const Submission& submission) override;
    Submission get(const std::string& id) const override;
    std::vector<Submission> for_assignment(const std::string& assignment_id) const override;
private:
    RecordStore records_;
};

class FileReportRepository final : public IReportRepository {
public:
    explicit FileReportRepository(std::filesystem::path root);
    void create(const BuildReport& report) override;
    BuildReport get(const std::string& submission_id) const override;
    std::vector<BuildReport> for_assignment(const std::string& assignment_id) const override;
private:
    RecordStore records_;
};

}
