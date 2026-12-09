#pragma once

#include <stdexcept>

namespace vyshbuild {

class InvalidFileIdError : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

class FileNotFoundError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class StorageError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

}
