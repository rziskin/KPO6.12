#include "FileStorage.h"
#include "TestSupport.h"

#include <future>
#include <set>
#include <vector>

namespace {

using namespace test_support;
using vyshbuild::FileStorage;
using vyshbuild::IFileStorage;
using vyshbuild::InvalidFileIdError;
using vyshbuild::FileNotFoundError;
using vyshbuild::StorageError;

void binary_round_trip() {
    TemporaryDirectory temporary;
    FileStorage concrete(temporary.path());
    IFileStorage& storage = concrete;
    const std::string content("abc\0\xff\r\n", 7);
    const std::string id = storage.save(content);
    require(storage.load(id) == content, "Binary content changed");
}

void empty_round_trip() {
    TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    require(storage.load(storage.save("")) == "", "Empty file was not preserved");
}

void independent_uploads() {
    TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    const std::string first = storage.save("same content");
    const std::string second = storage.save("same content");
    require(first != second, "Submissions must receive separate ids");
    require(storage.load(first) == "same content", "First upload changed");
    require(storage.load(second) == "same content", "Second upload changed");
}

void persistence() {
    TemporaryDirectory temporary;
    std::string id;
    {
        FileStorage storage(temporary.path());
        id = storage.save("persistent content");
    }
    FileStorage reopened(temporary.path());
    require(reopened.load(id) == "persistent content", "Data did not survive reopening");
}

void missing_file_throws() {
    TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    const std::string id = storage.save("removed");
    std::filesystem::remove_all(temporary.path() / id);
    require_throws<FileNotFoundError>([&] { storage.load(id); }, "Expected FileNotFoundError");
}

/* Проверяет отклонение путей, пустого id, неверной длины и символов вне алфавита. */
void invalid_ids_throw() {
    TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    const std::vector<std::string> ids = {
        "", "../outside", std::string(31, 'a'), std::string(33, 'a'),
        std::string(32, 'g'), std::string(32, 'A')
    };
    for (const auto& id : ids) {
        require_throws<InvalidFileIdError>([&] { storage.load(id); }, "Expected InvalidFileIdError");
    }
}

void invalid_root_throws() {
    TemporaryDirectory temporary;
    const auto path = temporary.path() / "occupied";
    write_fixture(path, "a regular file");
    require_throws<StorageError>([&] { FileStorage invalid(path); }, "Expected StorageError");
}

void broken_artifact_throws() {
    TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    const std::string id = storage.save("content");
    const auto path = temporary.path() / id / "content";
    std::filesystem::remove(path);
    std::filesystem::create_directory(path);
    require_throws<StorageError>([&] { storage.load(id); }, "Expected StorageError");
}

void failed_save_preserves_previous_data() {
    TemporaryDirectory temporary;
    const auto root = temporary.path() / "store";
    const auto backup = temporary.path() / "backup";
    FileStorage storage(root);
    const std::string id = storage.save("old content");
    std::filesystem::rename(root, backup);
    write_fixture(root, "occupied by a regular file");
    require_throws<StorageError>([&] { storage.save("new content"); }, "Expected StorageError");
    std::filesystem::remove(root);
    std::filesystem::rename(backup, root);
    require(storage.load(id) == "old content", "Existing artifact was damaged");
}

void concurrent_uploads() {
    TemporaryDirectory temporary;
    FileStorage storage(temporary.path());
    std::vector<std::future<std::string>> uploads;
    for (int i = 0; i < 8; ++i) {
        uploads.push_back(std::async(std::launch::async, [&storage, i] {
            return storage.save("upload-" + std::to_string(i));
        }));
    }
    std::set<std::string> ids;
    for (std::size_t i = 0; i < uploads.size(); ++i) {
        const std::string id = uploads[i].get();
        require(ids.insert(id).second, "Concurrent uploads shared an id");
        require(storage.load(id) == "upload-" + std::to_string(i), "Concurrent content changed");
    }
}

}

int main() {
    return test_support::run_tests({
        {"binary_round_trip", binary_round_trip},
        {"empty_round_trip", empty_round_trip},
        {"independent_uploads", independent_uploads},
        {"persistence", persistence},
        {"missing_file_throws", missing_file_throws},
        {"invalid_ids_throw", invalid_ids_throw},
        {"invalid_root_throws", invalid_root_throws},
        {"broken_artifact_throws", broken_artifact_throws},
        {"failed_save_preserves_previous_data", failed_save_preserves_previous_data},
        {"concurrent_uploads", concurrent_uploads}
    });
}
