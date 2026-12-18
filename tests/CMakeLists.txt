add_executable(unit_tests 
    test_stream.cpp 
    test_epoll.cpp
        test_client.cpp
)

target_link_libraries(unit_tests PRIVATE 
 ${PROJECT_NAME}
    GTest::gtest
    GTest::gtest_main
    Threads::Threads 
)


target_include_directories(unit_tests PRIVATE 
    ${CMAKE_SOURCE_DIR}/include 
    ${CMAKE_SOURCE_DIR}/src
)

include(GoogleTest)
gtest_discover_tests(unit_tests PROPERTIES TIMEOUT 10)