#include "FileStorage.h"
#include "Utilities.h"

#include <fstream>
#include <iostream>
#include <syncstream>
#include <system_error>
#include <utility>

namespace vyshbuild {
namespace {

/**
 * Атомарно резервирует папку, чтобы совпадение id не перезаписало чужой артефакт.
 * После десяти совпадений бросает StorageError.
 */
std::filesystem::path reserve_directory(const std::filesystem::path& root) {
    for (int attempt = 0; attempt < 10; ++attempt) {
        auto directory = root / new_id();
        if (std::filesystem::create_directory(directory)) {
            return directory;
        }
    }
    throw StorageError("Cannot allocate a unique file id");
}

/** Публикует content через rename только после успешной записи и закрытия content.tmp. */
void write_artifact(const std::filesystem::path& directory, const std::string& content) {
    std::ofstream output;
    output.exceptions(std::ios::failbit | std::ios::badbit);
    output.open(directory / "content.tmp", std::ios::binary);
    output.write(content.data(), static_cast<std::streamsize>(content.size()));
    output.close();
    std::filesystem::rename(directory / "content.tmp", directory / "content");
}

/** Ошибка уборки не должна скрыть исходное исключение записи, поэтому функция не бросает. */
void remove_incomplete_artifact(const std::filesystem::path& directory) noexcept {
    try {
        std::filesystem::remove_all(directory);
    } catch (const std::exception& error) {
        try {
            std::osyncstream(std::cerr) << "Storage cleanup failed: " << error.what() << '\n';
        } catch (...) {
        }
    } catch (...) {
    }
}

std::string read_artifact(const std::filesystem::path& path) {
    std::ifstream input;
    input.exceptions(std::ios::failbit | std::ios::badbit);
    input.open(path, std::ios::binary | std::ios::ate);
    std::string content(static_cast<std::size_t>(input.tellg()), '\0');
    input.seekg(0);
    input.read(content.data(), static_cast<std::streamsize>(content.size()));
    return content;
}

}

FileStorage::FileStorage(std::filesystem::path root) : root_(std::move(root)) {
    try {
        std::filesystem::create_directories(root_);
    } catch (const std::filesystem::filesystem_error& error) {
        throw StorageError(std::string("Cannot initialize storage: ") + error.what());
    }
}

std::string FileStorage::save(const std::string& content) {
    try {
        const auto directory = reserve_directory(root_);
        try {
            const std::string id = directory.filename().string();
            write_artifact(directory, content);
            return id;
        } catch (...) {
            remove_incomplete_artifact(directory);
            throw;
        }
    } catch (const StorageError&) {
        throw;
    } catch (const std::runtime_error& error) {
        throw StorageError(std::string("Cannot save artifact: ") + error.what());
    }
}

std::string FileStorage::load(const std::string& id) const {
    if (!is_id(id)) {
        throw InvalidFileIdError("File id must contain exactly 32 lowercase hexadecimal characters");
    }

    try {
        const auto path = root_ / id / "content";
        if (!std::filesystem::exists(path)) {
            throw FileNotFoundError("Artifact not found: " + id);
        }
        if (!std::filesystem::is_regular_file(path)) {
            throw StorageError("Stored artifact is not a regular file: " + id);
        }
        return read_artifact(path);
    } catch (const std::system_error& error) {
        throw StorageError(std::string("Cannot read artifact: ") + error.what());
    }
}

}
