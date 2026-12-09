#pragma once

#include "StoreController.h"

#include <httplib.h>

#include <iosfwd>
#include <string>

namespace vyshbuild {

class StoreServer final {
public:
    /**
     * Хранилище и diagnostics должны пережить сервер. Обработчики захватывают this,
     * поэтому после регистрации маршрутов объект нельзя копировать или перемещать.
     */
    StoreServer(IFileStorage& storage, std::ostream& diagnostics);

    StoreServer(const StoreServer&) = delete;
    StoreServer& operator=(const StoreServer&) = delete;
    StoreServer(StoreServer&&) = delete;
    StoreServer& operator=(StoreServer&&) = delete;

    /** Блокирует вызывающий поток; невозможность начать прослушивание приводит к runtime_error. */
    void run(const std::string& host, int port);

private:
    void configure_routes();

    void configure_errors();

    StoreController controller_;
    std::ostream& diagnostics_;
    httplib::Server server_;
};

}
