#include "BuildService.h"
#include "TestSupport.h"

#include <initializer_list>

namespace {

using test_support::require;

void expect_result(std::initializer_list<std::string> sources, bool expected) {
    const vyshbuild::CppMainAnalyzer analyzer;
    for (const auto& source : sources) {
        const auto result = analyzer.check(source);
        require(result.passed == expected, "Unexpected main detection result");
        require(result.rule == "cpp_main" && !result.details.empty(), "Missing rule or explanation");
    }
}

void standard_definitions() {
    expect_result({
        "int main() { return 0; }",
        "int main(void) {}",
        "int main(int argc, char** argv) { return argc; }",
        "int\n main \t(\nint argc, char *argv[]\n)\n{ return 0; }",
        "int /* return type */ main(/* parameters */) /* body */ {}",
        "int main(); int main() {}",
        "const int n = 1'000; int main() {}",
        "const int n = 0xFF'EE; int main() {}",
        "const auto c = u8'a'; int main() {}"
    }, true);
}

void missing_main() {
    expect_result({"hello", "int helper() {}", "int not_main() {}", "int main_helper() {}",
                   "void main() {}", "int domain() {}", "i/**/nt main() {}"}, false);
}

void comments_ignored() {
    expect_result({"// int main() {}", "/* int main() {} */", "/* unfinished int main() {}"}, false);
    expect_result({"// int main();\nint main() {}", "/* int main(); */ int main() {}"}, true);
}

void literals_ignored() {
    expect_result({
        R"test(const char* text = "int main() {}";)test",
        R"test(const char* text = "escaped \" int main() {}";)test",
        R"test(const auto text = R"(quote " int main() {} //)";)test",
        R"test(const auto text = u8R"tag(quote " int main() {})tag";)test",
        "'int main() {}'"
    }, false);
    expect_result({
        R"test(const auto text = R"tag(int main(); " )tag"; int main() {})test",
        R"test(const char quote = '\''; int main() {})test"
    }, true);
}

void declarations_and_calls_rejected() {
    expect_result({"int main();", "main();", "int result = main();", "int main(",
                   "int main()", "int main(int argc);"}, false);
}

void binary_and_empty_rejected() {
    expect_result({"", " \t\r\n", std::string("int main() {}") + '\0'}, false);
}

void long_input() {
    const vyshbuild::CppMainAnalyzer analyzer;
    require(analyzer.check(std::string(vyshbuild::max_file_size - 13, ' ') + "int main() {}").passed,
            "Main at end of large file was lost");
    require(!analyzer.check("int main(" + std::string(1024 * 1024, 'x')).passed,
            "Unterminated parameter list accepted");
}

}

int main() {
    return test_support::run_tests({
        {"standard_definitions", standard_definitions}, {"missing_main", missing_main},
        {"comments_ignored", comments_ignored}, {"literals_ignored", literals_ignored},
        {"declarations_and_calls_rejected", declarations_and_calls_rejected},
        {"binary_and_empty_rejected", binary_and_empty_rejected}, {"long_input", long_input}
    });
}
