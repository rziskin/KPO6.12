#pragma once

#include "IFileStorage.h"

#include <string>

namespace httplib {
struct Request;
struct Response;
}

namespace vyshbuild {

class StoreController final {
public:
    /** Хранилище заимствуется и должно существовать всё время жизни контроллера. */
    explicit StoreController(IFileStorage& storage);

    /** Проверяет доступность процесса, а не исправность диска. */
    void health(httplib::Response& response) const;

    /** Требует один multipart-файл file. Присланное имя не используется как путь на диске. */
    void upload(const httplib::Request& request, httplib::Response& response) const;

    void download(const std::string& id, httplib::Response& response) const;

private:
    IFileStorage& storage_;
};

}
