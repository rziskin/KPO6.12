#pragma once

#include <stdexcept>
#include <string>
#include <utility>

namespace vyshbuild {

class ValidationError : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

class NotFoundError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class PersistenceError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class ConflictError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class DependencyError : public std::runtime_error {
public:
    DependencyError(std::string service, int status, const std::string& message)
        : std::runtime_error(message), service_(std::move(service)), status_(status) {}

    const std::string& service() const noexcept { return service_; }

    int status() const noexcept { return status_; }

private:
    std::string service_;
    int status_;
};

class SubmissionProcessingError : public std::runtime_error {
public:
    SubmissionProcessingError(std::string id, std::string service, int status, bool state_saved)
        : std::runtime_error("Submission processing failed"), id_(std::move(id)),
          service_(std::move(service)), status_(status), state_saved_(state_saved) {}

    const std::string& submission_id() const noexcept { return id_; }

    const std::string& service() const noexcept { return service_; }

    int status() const noexcept { return status_; }

    /** false означает, что запись failed не удалась; на диске мог остаться промежуточный статус. */
    bool state_saved() const noexcept { return state_saved_; }

private:
    std::string id_;
    std::string service_;
    int status_;
    bool state_saved_;
};

}
