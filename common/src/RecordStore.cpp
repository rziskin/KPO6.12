#include "RecordStore.h"
#include "AppErrors.h"
#include "Utilities.h"

#include <fstream>
#include <utility>

namespace vyshbuild {
namespace {

constexpr std::size_t max_record_size = 64 * 1024;

std::string read_record(const std::filesystem::path& path) {
    if (!std::filesystem::is_regular_file(path)) {
        throw PersistenceError("Record is not a regular file");
    }
    const auto size = std::filesystem::file_size(path);
    if (size > max_record_size) {
        throw PersistenceError("Record exceeds 64 KiB");
    }
    std::ifstream input;
    input.exceptions(std::ios::failbit | std::ios::badbit);
    input.open(path, std::ios::binary);
    std::string content(static_cast<std::size_t>(size), '\0');
    input.read(content.data(), static_cast<std::streamsize>(content.size()));
    return content;
}

}

RecordStore::RecordStore(std::filesystem::path root) : root_(std::move(root)) {
    try {
        std::filesystem::create_directories(root_);
    } catch (const std::filesystem::filesystem_error& error) {
        throw PersistenceError(error.what());
    }
}

void RecordStore::create(const std::string& id, const std::string& content) {
    write(id, content, true);
}

void RecordStore::update(const std::string& id, const std::string& content) {
    write(id, content, false);
}

void RecordStore::write(const std::string& id, const std::string& content, bool create_only) {
    require_id(id);
    if (content.size() > max_record_size) throw PersistenceError("Record exceeds 64 KiB");
    std::lock_guard lock(mutex_);
    std::filesystem::path temporary;
    try {
        const auto destination = root_ / (id + ".record");
        const bool exists = std::filesystem::exists(destination);
        if (create_only && exists) throw ConflictError("Record already exists");
        if (!create_only && !exists) throw NotFoundError("Record not found");
        temporary = root_ / (id + "." + new_id() + ".tmp");
        std::ofstream output;
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.open(temporary, std::ios::binary);
        output.write(content.data(), static_cast<std::streamsize>(content.size()));
        output.close();
        std::filesystem::rename(temporary, destination);
    } catch (const std::system_error& error) {
        try {
            if (!temporary.empty()) std::filesystem::remove(temporary);
        } catch (...) {
        }
        throw PersistenceError(error.what());
    }
}

std::string RecordStore::get(const std::string& id) const {
    require_id(id);
    std::lock_guard lock(mutex_);
    try {
        const auto path = root_ / (id + ".record");
        if (!std::filesystem::exists(path)) throw NotFoundError("Record not found");
        return read_record(path);
    } catch (const std::system_error& error) {
        throw PersistenceError(error.what());
    }
}

std::vector<StoredRecord> RecordStore::all() const {
    std::lock_guard lock(mutex_);
    try {
        std::vector<StoredRecord> result;
        for (const auto& entry : std::filesystem::directory_iterator(root_)) {
            if (entry.path().extension() == ".record") {
                if (!is_id(entry.path().stem().string())) throw PersistenceError("Invalid record filename");
                result.push_back({entry.path().stem().string(), read_record(entry.path())});
            }
        }
        return result;
    } catch (const std::system_error& error) {
        throw PersistenceError(error.what());
    }
}

}
