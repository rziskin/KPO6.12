#pragma once

#include "ServicePorts.h"

namespace vyshbuild {

class HttpArtifactClient final : public IArtifactWriter, public IArtifactReader {
public:
    /** На каждый вызов создаётся отдельный HTTP-клиент, чтобы не делить соединение между потоками. */
    explicit HttpArtifactClient(std::string base_url);
    std::string put(const std::string& content) override;
    std::string get(const std::string& id) override;
private:
    std::string base_url_;
};

class HttpAnalysisClient final : public IAnalysisClient {
public:
    explicit HttpAnalysisClient(std::string base_url);
    BuildReport analyze(const AnalysisRequest& request) override;
    BuildReport get_report(const std::string& submission_id) override;
    std::vector<BuildReport> reports_for(const std::string& assignment_id) override;
private:
    std::string base_url_;
};

}
