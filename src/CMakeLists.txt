find_package(Protobuf REQUIRED)
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS proto/Rpcheader.proto)

file(GLOB_RECURSE SRC_FILES ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)
add_library(grpc_core STATIC ${SRC_FILES} ${PROTO_SRCS})
target_link_libraries(grpc_core PUBLIC protobuf zookeeper_mt)

target_include_directories(grpc_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/common
    ${CMAKE_CURRENT_SOURCE_DIR}/channel
    ${CMAKE_CURRENT_SOURCE_DIR}/provider
    ${CMAKE_CURRENT_SOURCE_DIR}/filter
    ${CMAKE_CURRENT_SOURCE_DIR}/pool
    ${CMAKE_CURRENT_SOURCE_DIR}/zk
    ${CMAKE_CURRENT_SOURCE_DIR}/proto
    ${CMAKE_CURRENT_BINARY_DIR}  # proto 生成的 .pb.h 落在此处
)
