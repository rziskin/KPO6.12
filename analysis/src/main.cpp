#include "FileRepositories.h"
#include "AnalysisServer.h"
#include "HttpClients.h"
#include "Utilities.h"

#include <iostream>

int main() {
    try {
        vyshbuild::FileReportRepository reports(vyshbuild::env_or("DATA_DIR", "data/analysis"));
        vyshbuild::HttpArtifactClient artifacts(vyshbuild::env_or("STORE_URL", "http://127.0.0.1:8081"));
        vyshbuild::CppMainAnalyzer analyzer;
        vyshbuild::BuildService service(artifacts, reports, analyzer);
        vyshbuild::AnalysisServer server(service, std::cerr);
        const auto host = vyshbuild::env_or("HOST", "127.0.0.1");
        const int port = vyshbuild::env_port("PORT", 8082);
        std::cout << "Starting Analysis at http://" << host << ':' << port << '\n' << std::flush;
        server.run(host, port);
    } catch (const std::exception& error) {
        std::cerr << "Analysis failed: " << error.what() << '\n';
        return 1;
    }
}
