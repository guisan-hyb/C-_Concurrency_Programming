cmake_minimum_required(VERSION 3.20)

project(distributed_lock_demo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(redis++ CONFIG REQUIRED)

set(DISTLOCK_SOURCES
    DistLock.cpp
    RedisConfig.cpp
    RedisMgr.cpp
)

add_library(distlock_demo STATIC
    ${DISTLOCK_SOURCES}
)

target_include_directories(distlock_demo PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(distlock_demo PUBLIC redis++::redis++)

if(MSVC)
    target_compile_options(distlock_demo PUBLIC /utf-8 /W4 /permissive-)
endif()

add_executable(day28-DistributeLock day28-DistributeLock.cpp)
target_link_libraries(day28-DistributeLock PRIVATE distlock_demo)

include(CTest)

if(BUILD_TESTING)
    add_executable(distlock_tests tests/distlock_tests.cpp)
    target_link_libraries(distlock_tests PRIVATE distlock_demo)

    add_test(NAME distlock_tests COMMAND distlock_tests)
    set_tests_properties(distlock_tests PROPERTIES
        SKIP_RETURN_CODE 77
        TIMEOUT 45
    )
endif()
