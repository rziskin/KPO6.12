#pragma once

#include "StorageExceptions.h"

#include <string>

namespace vyshbuild {

class IFileStorage {
public:
    virtual ~IFileStorage() = default;

    /**
     * Возвращает новый id из 32 строчных hex-символов, не меняя существующие артефакты.
     * Пустые файлы допустимы; сбой хранения приводит к StorageError.
     */
    virtual std::string save(const std::string& content) = 0;

    /**
     * Неверный id — InvalidFileIdError, отсутствие файла — FileNotFoundError, сбой чтения — StorageError.
     * Пустая строка является успешным результатом.
     */
    virtual std::string load(const std::string& id) const = 0;
};

}
