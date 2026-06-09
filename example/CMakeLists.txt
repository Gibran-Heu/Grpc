# 生成 user.pb.h / user.pb.cc
find_package(Protobuf REQUIRED)
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS user.proto)

# 服务端
add_executable(Gserver
    callee/Gserver.cc
    ${PROTO_SRCS}
)
target_include_directories(Gserver PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}          # user.pb.h 生成位置
    ${PROJECT_SOURCE_DIR}/src/include    # 框架头文件
)
target_link_libraries(Gserver PRIVATE grpc_core ${LIBS})

# 客户端
add_executable(Gclient
    caller/Gclient.cc
    ${PROTO_SRCS}
)
target_include_directories(Gclient PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}
    ${PROJECT_SOURCE_DIR}/src/include
)
target_link_libraries(Gclient PRIVATE grpc_core ${LIBS})
