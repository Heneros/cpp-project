cmake_minimum_required(VERSION 3.25)
project(cpp_tcp 
VERSION 1.0.0
DESCRIPTION "Epoll + thread-pool HTTP(S) server in modern C++"
LANGUAGES CXX)


find_package(Threads)
find_package(fmt REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)

set(CMAKE_CXX_STANDARD 23)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAkE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)



add_library(${PROJECT_NAME}
src/tcp_server.cpp
src/pipe_ret_t.cpp
src/connector.cpp
src/gzip.cpp  
src/routes.cpp 
src/http.cpp  
src/file.cpp  
src/tcp_client.cpp  
src/common.cpp
src/epoll.cpp
src/stream.cpp
src/listener.cpp
src/client.cpp
)


target_compile_options(${PROJECT_NAME} PUBLIC -Wall -Wextra -Wpedantic -Wshadow)


target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)


FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
enable_testing()
add_subdirectory(tests)


option(SERVER_EXAMPLE "Build SERVER" ON)
option(CLIENT_EXAMPLE "Build Client" ON)


target_compile_definitions(${PROJECT_NAME} PRIVATE 
    $<$<CONFIG:Debug>:LOG_COMPILE_LEVEL=0>   
    $<$<CONFIG:Release>:LOG_COMPILE_LEVEL=2> 
)


target_link_libraries(${PROJECT_NAME} PUBLIC 
OpenSSL::SSL 
OpenSSL::Crypto
fmt::fmt 
Threads::Threads 
   ZLIB::ZLIB  
)

if(SERVER_EXAMPLE)
        add_executable(tcp_server examples/server_example.cpp)
        target_compile_definitions(tcp_server PRIVATE SERVER_EXAMPLE)
        target_link_libraries(tcp_server PRIVATE ${PROJECT_NAME})
endif()

if(CLIENT_EXAMPLE)
    add_executable(tcp_client examples/client_example.cpp)
    target_compile_definitions(tcp_client PRIVATE CLIENT_EXAMPLE)
    target_link_libraries (tcp_client PRIVATE ${PROJECT_NAME} ${CMAKE_THREAD_LIBS_INIT})
endif()