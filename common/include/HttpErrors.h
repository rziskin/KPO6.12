#pragma once

#include <exception>
#include <iosfwd>
#include <stdexcept>
#include <string>

namespace vyshbuild {

class MissingFileError : public std::invalid_argument {
public:
    MissingFileError();
};

struct HttpErrorResponse {
    int status;
    std::string body;
};

/**
 * Преобразует исключение в HTTP-ответ; внутренние подробности пишет только в diagnostics.
 * Пустой exception_ptr считается внутренней ошибкой.
 */
HttpErrorResponse map_exception(std::exception_ptr error, std::ostream& diagnostics);

}
