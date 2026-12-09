#include "FileRepositories.h"
#include "GatewayServer.h"
#include "HttpClients.h"
#include "Utilities.h"

#include <iostream>

int main() {
    try {
        vyshbuild::FileSubmissionRepository submissions(vyshbuild::env_or("DATA_DIR", "data/gateway"));
        vyshbuild::HttpArtifactClient artifacts(vyshbuild::env_or("STORE_URL", "http://127.0.0.1:8081"));
        vyshbuild::HttpAnalysisClient analysis(vyshbuild::env_or("ANALYSIS_URL", "http://127.0.0.1:8082"));
        vyshbuild::SubmissionService service(submissions, artifacts, analysis, std::cerr);
        vyshbuild::ReportService reports(submissions, analysis);
        vyshbuild::GatewayServer server(service, reports, artifacts, std::cerr);
        const auto host = vyshbuild::env_or("HOST", "127.0.0.1");
        const int port = vyshbuild::env_port("PORT", 8080);
        std::cout << "Starting Gateway at http://" << host << ':' << port << '\n' << std::flush;
        server.run(host, port);
    } catch (const std::exception& error) {
        std::cerr << "Gateway failed: " << error.what() << '\n';
        return 1;
    }
}
