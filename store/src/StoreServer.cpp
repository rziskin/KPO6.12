#include "StoreServer.h"
#include "HttpErrors.h"
#include "WebSupport.h"

#include <stdexcept>

namespace vyshbuild {

StoreServer::StoreServer(IFileStorage& storage, std::ostream& diagnostics)
    : controller_(storage), diagnostics_(diagnostics) {
    configure_routes();
    configure_errors();
}

void StoreServer::configure_routes() {
    server_.Get("/health", [this](const httplib::Request&, httplib::Response& response) {
        controller_.health(response);
    });
    server_.Post("/files", [this](const httplib::Request& request, httplib::Response& response) {
        controller_.upload(request, response);
    });
    server_.Get(R"(/files/([^/]+))", [this](const httplib::Request& request, httplib::Response& response) {
        controller_.download(request.matches[1].str(), response);
    });
}

void StoreServer::configure_errors() {
    configure_web_server(server_, diagnostics_);
}

void StoreServer::run(const std::string& host, int port) {
    if (!server_.listen(host, port)) {
        throw std::runtime_error("Cannot start Store on " + host + ":" + std::to_string(port));
    }
}

}
