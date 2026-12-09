#pragma once

#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace vyshbuild {

struct StoredRecord {
    std::string id;
    std::string content;
};

class RecordStore final {
public:
    explicit RecordStore(std::filesystem::path root);

    /** Существующий id приводит к ConflictError. */
    void create(const std::string& id, const std::string& content);

    /** Атомарно заменяет запись; неизвестный id приводит к NotFoundError. */
    void update(const std::string& id, const std::string& content);

    std::string get(const std::string& id) const;

    /** Возвращает id из имени файла вместе с содержимым; временные файлы пропускает. */
    std::vector<StoredRecord> all() const;

private:
    /** Блокировка охватывает проверку существования, запись временного файла и rename. */
    void write(const std::string& id, const std::string& content, bool create_only);

    std::filesystem::path root_;
    mutable std::mutex mutex_;
};

}
