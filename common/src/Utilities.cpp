#include "Utilities.h"
#include "AppErrors.h"
#include "Models.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <random>
#include <sstream>

namespace vyshbuild {

std::string new_id() {
    constexpr char hex[] = "0123456789abcdef";
    std::random_device generator;
    std::uniform_int_distribution<int> byte(0, 255);
    std::string id;
    id.reserve(32);
    for (int i = 0; i < 16; ++i) {
        const int value = byte(generator);
        id += hex[value >> 4];
        id += hex[value & 15];
    }
    return id;
}

bool is_id(std::string_view value) {
    return value.size() == 32 && std::all_of(value.begin(), value.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    });
}

void require_id(const std::string& value) {
    if (!is_id(value)) {
        throw ValidationError("Id must contain exactly 32 lowercase hexadecimal characters");
    }
}

void require_label(const std::string& value, const std::string& field, std::size_t limit) {
    const bool invalid = std::any_of(value.begin(), value.end(), [](unsigned char c) {
        return c < 32 || c == 127;
    });
    const bool blank = std::all_of(value.begin(), value.end(), [](unsigned char c) { return c == ' '; });
    if (value.empty() || value.size() > limit || invalid || blank) {
        throw ValidationError(field + " must be nonempty, contain no control characters and fit " +
                              std::to_string(limit) + " bytes");
    }
}

void require_assignment_id(const std::string& value) {
    require_label(value, "assignment_id");
    if (value.find_first_of("/\\?#") != std::string::npos) {
        throw ValidationError("assignment_id must not contain slash, backslash, question mark or hash");
    }
}

std::string utc_now() {
    const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm utc{};
    if (gmtime_r(&now, &utc) == nullptr) {
        throw std::runtime_error("Cannot determine UTC time");
    }
    std::ostringstream result;
    result << std::put_time(&utc, "%Y-%m-%dT%H:%M:%SZ");
    return result.str();
}

std::string json_string(std::string_view value) {
    constexpr char hex[] = "0123456789abcdef";
    std::string result = "\"";
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') {
            result += '\\';
            result += static_cast<char>(c);
        } else if (c < 32) {
            result += "\\u00";
            result += hex[c >> 4];
            result += hex[c & 15];
        } else {
            result += static_cast<char>(c);
        }
    }
    result += '"';
    return result;
}

std::string env_or(const char* name, const std::string& fallback) {
    const char* value = std::getenv(name);
    return value != nullptr && *value != '\0' ? value : fallback;
}

int env_port(const char* name, int fallback) {
    const auto value = env_or(name, std::to_string(fallback));
    try {
        std::size_t consumed = 0;
        const int port = std::stoi(value, &consumed);
        if (consumed != value.size() || port < 1 || port > 65535) {
            throw std::invalid_argument("range");
        }
        return port;
    } catch (const std::exception&) {
        throw ValidationError(std::string(name) + " must be an integer from 1 to 65535");
    }
}

std::string status_name(SubmissionStatus status) {
    switch (status) {
        case SubmissionStatus::received: return "received";
        case SubmissionStatus::stored: return "stored";
        case SubmissionStatus::completed: return "completed";
        case SubmissionStatus::failed: return "failed";
    }
    throw PersistenceError("Invalid submission status");
}

SubmissionStatus parse_status(const std::string& value) {
    if (value == "received") return SubmissionStatus::received;
    if (value == "stored") return SubmissionStatus::stored;
    if (value == "completed") return SubmissionStatus::completed;
    if (value == "failed") return SubmissionStatus::failed;
    throw PersistenceError("Unknown persisted submission status");
}

}
