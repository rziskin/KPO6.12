#pragma once

#include "BuildService.h"
#include <httplib.h>
#include <iosfwd>

namespace vyshbuild {

class AnalysisServer final {
public:
    AnalysisServer(BuildService& service, std::ostream& diagnostics);
    AnalysisServer(const AnalysisServer&) = delete;
    AnalysisServer& operator=(const AnalysisServer&) = delete;
    AnalysisServer(AnalysisServer&&) = delete;
    AnalysisServer& operator=(AnalysisServer&&) = delete;
    void run(const std::string& host, int port);
private:
    BuildService& service_;
    httplib::Server server_;
};

}
