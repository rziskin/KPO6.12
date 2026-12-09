#pragma once

#include "Models.h"

namespace vyshbuild {

class ISubmissionRepository {
public:
    virtual ~ISubmissionRepository() = default;
    /** Существующий id приводит к ConflictError. */
    virtual void create(const Submission& submission) = 0;
    /** Отсутствующая запись приводит к NotFoundError. */
    virtual void update(const Submission& submission) = 0;
    /** При отсутствии сдачи бросает NotFoundError. */
    virtual Submission get(const std::string& id) const = 0;
    /** Порядок результата: время создания, затем id. */
    virtual std::vector<Submission> for_assignment(const std::string& assignment_id) const = 0;
};

class IReportRepository {
public:
    virtual ~IReportRepository() = default;
    /** Для каждой сдачи сохраняется один отчёт; повторное создание приводит к ConflictError. */
    virtual void create(const BuildReport& report) = 0;
    /** При отсутствии отчёта бросает NotFoundError. */
    virtual BuildReport get(const std::string& submission_id) const = 0;
    /** Порядок результата: время создания, затем id сдачи. */
    virtual std::vector<BuildReport> for_assignment(const std::string& assignment_id) const = 0;
};

}
