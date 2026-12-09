#pragma once

#include "IFileStorage.h"

#include <filesystem>
#include <string>

namespace vyshbuild {

class FileStorage : public IFileStorage {
public:
    /** Создаёт корневую папку; ошибки файловой системы преобразует в StorageError. */
    explicit FileStorage(std::filesystem::path root);

    std::string save(const std::string& content) override;

    std::string load(const std::string& id) const override;

private:
    std::filesystem::path root_;
};

}
