#pragma once

#include "JsonCodec.h"
#include <iosfwd>

namespace httplib {
class Server;
struct Request;
struct Response;
}

namespace vyshbuild {

/** Устанавливает ограничения запросов, таймауты и общую границу обработки исключений. */
void configure_web_server(httplib::Server& server, std::ostream& diagnostics);
/** Проверяет только процесс: состояние диска и зависимостей не учитывается. */
void register_health(httplib::Server& server);
void respond_json(httplib::Response& response, const Json& value, int status = 200);
/** Невалидный UTF-8 в параметре маршрута приводит к ValidationError до формирования ответа. */
std::string route_parameter(const httplib::Request& request);

}
