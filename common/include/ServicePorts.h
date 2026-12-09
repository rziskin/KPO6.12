#pragma once

#include "Models.h"

namespace vyshbuild {

class IArtifactWriter {
public:
    virtual ~IArtifactWriter() = default;
    /** Сетевые сбои выражаются DependencyError. */
    virtual std::string put(const std::string& content) = 0;
};

class IArtifactReader {
public:
    virtual ~IArtifactReader() = default;
    /** Отсутствие артефакта выражается NotFoundError; сбои зависимости — DependencyError. */
    virtual std::string get(const std::string& id) = 0;
};

class IAnalysisClient {
public:
    virtual ~IAnalysisClient() = default;
    virtual BuildReport analyze(const AnalysisRequest& request) = 0;
    virtual BuildReport get_report(const std::string& submission_id) = 0;
    virtual std::vector<BuildReport> reports_for(const std::string& assignment_id) = 0;
};

}
