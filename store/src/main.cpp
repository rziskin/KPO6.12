#include "FileStorage.h"
#include "StoreServer.h"
#include "Utilities.h"

#include <exception>
#include <iostream>
#include <stdexcept>

/** Первый аргумент командной строки имеет приоритет над DATA_DIR. */
int main(int argc, char* argv[]) {
    try {
        if (argc > 2) {
            throw std::invalid_argument("Usage: store_service [data_directory]");
        }

        vyshbuild::FileStorage storage(argc == 2 ? argv[1] : vyshbuild::env_or("DATA_DIR", "data/store"));
        vyshbuild::StoreServer server(storage, std::cerr);
        const auto host = vyshbuild::env_or("HOST", "127.0.0.1");
        const int port = vyshbuild::env_port("PORT", 8081);
        std::cout << "Starting Store at http://" << host << ':' << port << '\n' << std::flush;
        server.run(host, port);
    } catch (const std::exception& error) {
        std::cerr << "Store failed: " << error.what() << '\n';
        return 1;
    }
}
