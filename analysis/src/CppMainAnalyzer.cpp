#include "BuildService.h"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace vyshbuild {
namespace {

bool identifier_character(unsigned char c) {
    return std::isalnum(c) || c == '_' || c >= 128;
}

std::size_t quoted_end(std::string_view source, std::size_t start) {
    const char quote = source[start];
    for (auto i = start + 1; i < source.size(); ++i) {
        if (source[i] == '\\') ++i;
        else if (source[i] == quote) return i + 1;
    }
    return source.size();
}

std::size_t raw_string_end(std::string_view source, std::size_t start) {
    const auto delimiter_start = start + 2;
    auto open = delimiter_start;
    while (open < source.size() && open - delimiter_start <= 16 && source[open] != '(') {
        const auto c = static_cast<unsigned char>(source[open]);
        if (std::isspace(c) || c == ')' || c == '\\') return source.size();
        ++open;
    }
    if (open == source.size() || open - delimiter_start > 16) return source.size();
    const auto closing = ")" + std::string(source.substr(delimiter_start, open - delimiter_start)) + '"';
    const auto end = source.find(closing, open + 1);
    return end == std::string_view::npos ? source.size() : end + closing.size();
}

/** Заменяет комментарии и литералы пробелами, чтобы не склеивать соседние части идентификаторов. */
std::string code_only(const std::string& source) {
    std::string result = source;
    for (std::size_t i = 0; i < source.size();) {
        const auto start = i;
        if (source.compare(i, 2, "//") == 0) {
            i = source.find('\n', i + 2);
            if (i == std::string::npos) i = source.size();
        } else if (source.compare(i, 2, "/*") == 0) {
            const auto end = source.find("*/", i + 2);
            i = end == std::string::npos ? source.size() : end + 2;
        } else if (source.compare(i, 2, "R\"") == 0) {
            i = raw_string_end(source, i);
        } else if (source[i] == '"' || source[i] == '\'') {
            i = quoted_end(source, i);
        } else {
            if (std::isdigit(static_cast<unsigned char>(source[i])) &&
                (i == 0 || !identifier_character(static_cast<unsigned char>(source[i - 1])))) {
                do { ++i; }
                while (i < source.size() && (identifier_character(static_cast<unsigned char>(source[i])) ||
                                             source[i] == '\'' || source[i] == '.'));
            } else {
                ++i;
            }
            continue;
        }
        std::fill(result.begin() + start, result.begin() + i, ' ');
    }
    return result;
}

std::string_view next_token(std::string_view source, std::size_t& position) {
    while (position < source.size() && std::isspace(static_cast<unsigned char>(source[position]))) ++position;
    const auto start = position;
    if (position == source.size()) return {};
    if (identifier_character(static_cast<unsigned char>(source[position]))) {
        do { ++position; }
        while (position < source.size() && identifier_character(static_cast<unsigned char>(source[position])));
    } else {
        ++position;
    }
    return source.substr(start, position - start);
}

/** Ищет начало определения int main(...) {; содержимое параметров и тела не проверяет. */
bool has_main_definition(std::string_view source) {
    std::size_t position = 0;
    std::string_view previous;
    for (auto token = next_token(source, position); !token.empty(); token = next_token(source, position)) {
        if (previous == "int" && token == "main" && next_token(source, position) == "(") {
            std::size_t depth = 1;
            while (depth != 0) {
                const auto parameter = next_token(source, position);
                if (parameter.empty()) return false;
                if (parameter == "(") ++depth;
                else if (parameter == ")") --depth;
            }
            if (next_token(source, position) == "{") return true;
        }
        previous = token;
    }
    return false;
}

}

CheckResult CppMainAnalyzer::check(const std::string& content) const {
    if (content.empty()) return {false, "cpp_main", "File is empty; expected a C++ source file with int main(...)."};
    if (content.find('\0') != std::string::npos) {
        return {false, "cpp_main", "File contains NUL bytes; expected a C++ source file."};
    }
    const bool passed = has_main_definition(code_only(content));
    return {passed, "cpp_main", passed
        ? "Found int main(...) followed by a function body. Compilation was not performed."
        : "No int main(...) definition found outside comments and literals."};
}

}
