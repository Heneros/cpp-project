cmake_minimum_required(VERSION 3.24)
project(cpp_tcp VERSION 1.0.0
        DESCRIPTION "Epoll + thread-pool HTTP(S) server in modern C++"
LANGUAGES CX
)


find_package(Threads)
find_package(fmt REQUIRED)
find_package(OpenSSL REQUIRED)



set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


include(FetchContent)