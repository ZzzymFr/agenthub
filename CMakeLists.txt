cmake_minimum_required(VERSION 3.21)
project(agenthub LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)

include(cmake/Libcurl.cmake)

find_package(nlohmann_json 3.11 QUIET)
if(NOT TARGET nlohmann_json::nlohmann_json)
    include(FetchContent)
    if(POLICY CMP0135)
        cmake_policy(SET CMP0135 NEW)
    endif()
    FetchContent_Declare(nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
        TLS_VERIFY TRUE
        URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    )
    FetchContent_MakeAvailable(nlohmann_json)
    configure_file("${nlohmann_json_SOURCE_DIR}/LICENSE.MIT"
                   "${CMAKE_CURRENT_BINARY_DIR}/nlohmann-json-LICENSE.txt" COPYONLY)
endif()

add_library(agenthub SHARED
    src/agenthub.cpp
    src/user_setting.cpp
    src/session/session.cpp
    src/session/session_manager.cpp
    src/network/client.cpp
    src/network/websocket.cpp
    include/delegate.h
    include/network/client.h
    include/provider.h
    include/sessions/session.h
    include/sessions/session_manager.h
    include/user_settings.h
    include/tool/tools.h
    src/providers.cpp
)
target_compile_features(agenthub PUBLIC cxx_std_11)
target_include_directories(agenthub PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(agenthub PRIVATE CURL::libcurl nlohmann_json::nlohmann_json)

if(WIN32)
    set_target_properties(agenthub PROPERTIES PREFIX "" WINDOWS_EXPORT_ALL_SYMBOLS ON)

    # 编译器运行库不在 TARGET_RUNTIME_DLLS 的依赖列表里。
    set(compiler_dlls "")
    if(MSVC)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
        set(CMAKE_INSTALL_DEBUG_LIBRARIES TRUE)
        include(InstallRequiredSystemLibraries)
        # 调试运行库仅供本机调试，不混入发布目录。
        set(debug_filter "$<IF:$<CONFIG:Debug>,INCLUDE,EXCLUDE>")
        set(compiler_dlls "$<FILTER:${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS},${debug_filter},/Debug_NonRedist/>")
    elseif(MINGW)
        get_filename_component(compiler_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
        file(GLOB compiler_dlls
            "${compiler_dir}/libgcc_s_*-1.dll"
            "${compiler_dir}/libstdc++-6.dll"
            "${compiler_dir}/libwinpthread-1.dll"
            "${compiler_dir}/libc++.dll"
            "${compiler_dir}/libunwind.dll"
        )
    endif()

    add_custom_command(TARGET agenthub POST_BUILD
        COMMAND "${CMAKE_COMMAND}"
            "-DDLLS=$<TARGET_RUNTIME_DLLS:agenthub>;${compiler_dlls}"
            "-DDESTINATION=$<TARGET_FILE_DIR:agenthub>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CopyRuntimeDlls.cmake"
        VERBATIM
    )
endif()

option(AGENTHUB_BUILD_TESTS "Build AgentHub integration tests" OFF)
if(AGENTHUB_BUILD_TESTS)
    enable_testing()
    add_executable(delegate_test tests/delegate_test.cpp)
    target_link_libraries(delegate_test PRIVATE agenthub)
    add_test(NAME delegate_broadcast COMMAND delegate_test)

    add_executable(session_test tests/session_test.cpp)
    target_link_libraries(session_test PRIVATE agenthub nlohmann_json::nlohmann_json)
    add_test(NAME session_save COMMAND session_test)

    find_package(Python3 3.7 REQUIRED COMPONENTS Interpreter)
    add_executable(network_test tests/network_test.cpp)
    target_link_libraries(network_test PRIVATE agenthub)
    if(NOT AGENTHUB_USE_SYSTEM_CURL)
        target_compile_definitions(network_test PRIVATE REQUIRE_WSS)
    endif()
    add_test(NAME network COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/network_server.py" $<TARGET_FILE:network_test>)
    set_tests_properties(network PROPERTIES TIMEOUT 30)
endif()

# 仅在本机装有 Doxygen 时提供独立的文档目标。
find_package(Doxygen QUIET COMPONENTS doxygen)
if(Doxygen_FOUND)
    add_custom_target(docs
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/docs"
        COMMAND "${CMAKE_COMMAND}" -E env "AGENTHUB_DOCS_DIR=${CMAKE_CURRENT_BINARY_DIR}"
                "$<TARGET_FILE:Doxygen::doxygen>" Doxyfile
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        COMMENT "Generating AgentHub API documentation"
        VERBATIM
    )
endif()
