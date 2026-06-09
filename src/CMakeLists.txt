file(GLOB SRC_FILES ${CMAKE_CURRENT_SOURCE_DIR}/*.cc)
add_library(grpc_core STATIC ${SRC_FILES})
target_link_libraries(grpc_core PUBLIC protobuf zookeeper_mt)
target_include_directories(grpc_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)