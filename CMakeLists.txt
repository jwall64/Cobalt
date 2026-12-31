cmake_minimum_required(VERSION 4.0)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

project(Cobalt LANGUAGES CXX)

option(CO_BUILD_TESTS "Build Tests" ON)
option(CO_ENABLE_ASAN "Enable AddressSanitizer" OFF)
option(CO_BUILD_SHARED "Build as Shared Library" OFF)

set(CO_ROOT_DIR ${CMAKE_CURRENT_LIST_DIR})
set(CO_SRC_DIR ${CO_ROOT_DIR}/src)
set(CO_INCLUDE_DIR ${CO_ROOT_DIR}/include)

file(GLOB_RECURSE CO_SOURCES ${CO_SRC_DIR}/**.cpp)
file(GLOB_RECURSE CO_HEADERS ${CO_INCLUDE_DIR}/**.hpp)

if(CO_BUILD_SHARED)
    add_library(Cobalt SHARED ${CO_SOURCES})
    set_target_properties(Cobalt PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        C_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
    )
    target_compile_definitions(Cobalt PUBLIC CO_BUILD_SHARED)
    target_compile_definitions(Cobalt PRIVATE CO_EXPORT)
else()
    add_library(Cobalt STATIC ${CO_SOURCES})
endif()
target_include_directories(Cobalt PUBLIC ${CO_INCLUDE_DIR})
target_include_directories(Cobalt PRIVATE ${CO_SRC_DIR})
target_precompile_headers(Cobalt PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:${CO_HEADERS}>")

if(WIN32)
    target_link_libraries(Cobalt PUBLIC
        synchronization
        ws2_32
        bcrypt
    )
endif()


if(CO_BUILD_TESTS)

    include(cmake/CPM.cmake)
    CPMAddPackage(
        NAME googletest
        GIT_REPOSITORY "https://github.com/google/googletest"
        GIT_TAG "v1.18.0"
        OPTIONS
            "INSTALL_GTEST OFF"
            "BUILD_GMOCK OFF"
    )

    enable_testing()

    file(GLOB_RECURSE CO_TEST_SOURCES ${CO_ROOT_DIR}/test/**.cpp)

    add_executable(Cobalt_Test ${CO_TEST_SOURCES})
    target_link_libraries(Cobalt_Test PRIVATE Cobalt)
    target_link_libraries(Cobalt_Test PRIVATE GTest::gtest_main)
        
    include(GoogleTest)
    gtest_discover_tests(Cobalt_Test)

endif()
