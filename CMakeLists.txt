cmake_minimum_required(VERSION 3.16)
project(Krpc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(krpc_wire src/frame_codec.cpp)
target_include_directories(krpc_wire PUBLIC include)
target_compile_options(krpc_wire PRIVATE -Wall -Wextra -Wpedantic)

find_package(Protobuf 3.12 REQUIRED)
protobuf_generate_cpp(KRPC_PROTO_SOURCES KRPC_PROTO_HEADERS proto/rpc_header.proto)

add_library(krpc_rpc src/rpc_request.cpp src/service_registry.cpp ${KRPC_PROTO_SOURCES} ${KRPC_PROTO_HEADERS})
target_include_directories(krpc_rpc PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(krpc_rpc PUBLIC krpc_wire PRIVATE protobuf::libprotobuf)
target_compile_options(krpc_rpc PRIVATE -Wall -Wextra -Wpedantic)

find_package(Threads REQUIRED)
find_path(MUDUO_INCLUDE_DIR muduo/net/TcpServer.h)
find_library(MUDUO_NET_LIBRARY muduo_net)
find_library(MUDUO_BASE_LIBRARY muduo_base)
if(NOT MUDUO_INCLUDE_DIR OR NOT MUDUO_NET_LIBRARY OR NOT MUDUO_BASE_LIBRARY)
    message(FATAL_ERROR "Muduo headers, muduo_net and muduo_base are required")
endif()

add_library(krpc_tcp src/rpc_client.cpp src/rpc_server.cpp)
target_include_directories(krpc_tcp SYSTEM PUBLIC ${MUDUO_INCLUDE_DIR})
target_link_libraries(krpc_tcp PUBLIC krpc_rpc ${MUDUO_NET_LIBRARY} ${MUDUO_BASE_LIBRARY} Threads::Threads)
target_compile_options(krpc_tcp PRIVATE -Wall -Wextra -Wpedantic)

add_executable(krpc_echo examples/echo.cpp)
target_link_libraries(krpc_echo PRIVATE krpc_tcp protobuf::libprotobuf)
target_compile_options(krpc_echo PRIVATE -Wall -Wextra -Wpedantic)

include(CTest)
if(BUILD_TESTING)
    add_executable(krpc_frame_codec_test tests/frame_codec_test.cpp)
    target_link_libraries(krpc_frame_codec_test PRIVATE krpc_wire)
    target_compile_options(krpc_frame_codec_test PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME krpc_frame_codec_test COMMAND krpc_frame_codec_test)

    add_executable(krpc_rpc_request_test tests/rpc_request_test.cpp)
    target_link_libraries(krpc_rpc_request_test PRIVATE krpc_rpc)
    target_compile_options(krpc_rpc_request_test PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME krpc_rpc_request_test COMMAND krpc_rpc_request_test)

    add_executable(krpc_service_registry_test tests/service_registry_test.cpp)
    target_link_libraries(krpc_service_registry_test PRIVATE krpc_rpc)
    target_compile_options(krpc_service_registry_test PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME krpc_service_registry_test COMMAND krpc_service_registry_test)

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME krpc_tcp_round_trip_test
        COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/tcp_round_trip_test.py
                $<TARGET_FILE:krpc_echo>)

    set_tests_properties(krpc_frame_codec_test krpc_rpc_request_test
                         krpc_service_registry_test krpc_tcp_round_trip_test PROPERTIES TIMEOUT 15)
endif()
