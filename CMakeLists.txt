cmake_minimum_required(VERSION 3.22)
project(VyshBuild LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VYSHBUILD_BUILD_HTTP "Build the three HTTP applications (downloads dependencies)" ON)
option(VYSHBUILD_INTEGRATION_TESTS "Enable integration tests with three local HTTP processes" ON)
find_package(Threads REQUIRED)

add_library(common_contract INTERFACE)
target_include_directories(common_contract INTERFACE common/include)
add_library(store_contract INTERFACE)
target_include_directories(store_contract INTERFACE store/include)
target_link_libraries(store_contract INTERFACE common_contract)

add_library(common_core common/src/Utilities.cpp common/src/RecordStore.cpp common/src/Repositories.cpp)
target_link_libraries(common_core PUBLIC common_contract Threads::Threads)
add_library(file_storage store/src/FileStorage.cpp)
target_link_libraries(file_storage PUBLIC store_contract PRIVATE common_core)
add_library(http_error_mapping common/src/HttpErrors.cpp)
target_link_libraries(http_error_mapping PUBLIC common_contract PRIVATE common_core)
add_library(analysis_core analysis/src/BuildService.cpp analysis/src/CppMainAnalyzer.cpp)
target_include_directories(analysis_core PUBLIC analysis/include)
target_link_libraries(analysis_core PUBLIC common_core)
add_library(gateway_core gateway/src/SubmissionService.cpp gateway/src/ReportService.cpp)
target_include_directories(gateway_core PUBLIC gateway/include)
target_link_libraries(gateway_core PUBLIC common_core)

if(VYSHBUILD_BUILD_HTTP)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
    set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(httplib
        URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.70.0.tar.gz
        URL_HASH SHA256=8692d235059c79e96967688f172e9db0ae3a3aebceeeadbe8606f28418775a48
        TIMEOUT 30
    )
    FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
        URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
        TIMEOUT 30
    )
    FetchContent_MakeAvailable(httplib nlohmann_json)

    add_library(common_http common/src/JsonCodec.cpp common/src/HttpClients.cpp common/src/WebSupport.cpp)
    target_link_libraries(common_http PUBLIC common_core httplib::httplib nlohmann_json::nlohmann_json http_error_mapping)
    add_library(store_http store/src/StoreController.cpp store/src/StoreServer.cpp)
    target_link_libraries(store_http PUBLIC store_contract common_http)
    add_library(analysis_http analysis/src/AnalysisServer.cpp)
    target_link_libraries(analysis_http PUBLIC analysis_core common_http)
    add_library(gateway_http gateway/src/GatewayServer.cpp)
    target_link_libraries(gateway_http PUBLIC gateway_core common_http)

    add_executable(store_service store/src/main.cpp)
    target_link_libraries(store_service PRIVATE file_storage store_http)
    add_executable(analysis_service analysis/src/main.cpp)
    target_link_libraries(analysis_service PRIVATE analysis_http)
    add_executable(gateway_service gateway/src/main.cpp)
    target_link_libraries(gateway_service PRIVATE gateway_http)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(file_storage_tests tests/FileStorageTests.cpp)
    target_link_libraries(file_storage_tests PRIVATE file_storage Threads::Threads)
    add_test(NAME FileStorage COMMAND file_storage_tests)
    add_executable(http_error_tests tests/HttpErrorTests.cpp)
    target_link_libraries(http_error_tests PRIVATE http_error_mapping)
    add_test(NAME HttpErrors COMMAND http_error_tests)
    add_executable(workflow_tests tests/WorkflowTests.cpp)
    target_link_libraries(workflow_tests PRIVATE file_storage gateway_core analysis_core)
    add_test(NAME Workflow COMMAND workflow_tests)
    set_tests_properties(Workflow PROPERTIES TIMEOUT 30)

    add_executable(report_service_tests tests/ReportServiceTests.cpp)
    target_link_libraries(report_service_tests PRIVATE gateway_core)
    add_test(NAME ReportService COMMAND report_service_tests)

    add_executable(cpp_main_analyzer_tests tests/CppMainAnalyzerTests.cpp)
    target_link_libraries(cpp_main_analyzer_tests PRIVATE analysis_core)
    add_test(NAME CppMainAnalyzer COMMAND cpp_main_analyzer_tests)
    set_tests_properties(CppMainAnalyzer PROPERTIES TIMEOUT 15)

    if(VYSHBUILD_BUILD_HTTP)
        add_executable(http_contract_tests tests/HttpContractTests.cpp)
        target_link_libraries(http_contract_tests PRIVATE store_http file_storage)
        add_test(NAME HttpContracts COMMAND http_contract_tests)
    endif()

    if(VYSHBUILD_BUILD_HTTP AND VYSHBUILD_INTEGRATION_TESTS)
        find_package(Python3 COMPONENTS Interpreter REQUIRED)
        add_test(NAME HttpIntegration COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/http_integration.py
            --bin-dir $<TARGET_FILE_DIR:gateway_service>)
        set_tests_properties(HttpIntegration PROPERTIES TIMEOUT 120 LABELS integration)
    endif()
endif()
