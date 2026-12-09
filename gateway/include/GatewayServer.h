#pragma once

#include "SubmissionService.h"
#include "ReportService.h"
#include <httplib.h>
#include <iosfwd>

namespace vyshbuild {

class GatewayServer final {
public:
    GatewayServer(SubmissionService& submissions, ReportService& reports, IArtifactReader& artifacts,
                  std::ostream& diagnostics);
    GatewayServer(const GatewayServer&) = delete;
    GatewayServer& operator=(const GatewayServer&) = delete;
    GatewayServer(GatewayServer&&) = delete;
    GatewayServer& operator=(GatewayServer&&) = delete;
    void run(const std::string& host, int port);
private:
    void configure_api();
    SubmissionService& submissions_;
    ReportService& reports_;
    IArtifactReader& artifacts_;
    httplib::Server server_;
};

}
