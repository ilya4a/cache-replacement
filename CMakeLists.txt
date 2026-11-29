cmake_minimum_required(VERSION 3.12)
project(bufcache LANGUAGES CXX)

option(BUFCACHE_BUILD_DEMO "Build the bufcache example" OFF)

add_library(bufcache
    src/buffer_cache.cpp
    src/policies/lru_policy.cpp
    src/policies/two_q_policy.cpp
)

target_include_directories(bufcache PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(bufcache PUBLIC cxx_std_17)
set_target_properties(bufcache PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)

if(BUFCACHE_BUILD_DEMO)
    add_executable(bufcache_demo main.cpp)
    target_link_libraries(bufcache_demo PRIVATE bufcache)
    set_target_properties(bufcache_demo PROPERTIES
        CXX_EXTENSIONS NO
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_BINARY_DIR}"
    )
endif()

add_library(cache_experiment_support STATIC EXCLUDE_FROM_ALL
    experiments/traces.cpp
    experiments/runner.cpp
    experiments/results.cpp
)
target_include_directories(cache_experiment_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/experiments")
target_link_libraries(cache_experiment_support PUBLIC bufcache)

add_executable(cache_experiment EXCLUDE_FROM_ALL experiments/main.cpp)
target_link_libraries(cache_experiment PRIVATE bufcache cache_experiment_support)
set_target_properties(cache_experiment PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_BINARY_DIR}"
)

include(CTest)
if(BUILD_TESTING)
    add_executable(bufcache_tests
        tests/main.cpp
        tests/buffer_cache_tests.cpp
        tests/experiment_tests.cpp
    )
    target_link_libraries(bufcache_tests PRIVATE bufcache cache_experiment_support)
    add_test(NAME buffer_cache COMMAND bufcache_tests buffer_cache)
    add_test(NAME experiment_code COMMAND bufcache_tests experiment_code)
endif()
