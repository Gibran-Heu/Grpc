#pragma once

#include <string>
#include <google/protobuf/message.h>
#include "RpcController.h"
#include "ConnectionPool.h"

class RpcFilterChain; // 前向声明

struct RpcContext
{
    std::string service_name;
    std::string method_name;
    const google::protobuf::Message *request;    // 不持有所有权，Filter 链内只读
    google::protobuf::Message *response;         // 不持有所有权，由末端 Invoker 写入
    RpcController *controller;                   // 不持有所有权，非线程安全
    ConnectionPool *pool;                        // 不持有所有权，生命周期由 RpcChannel 保证长于链执行
};

class RpcFilter
{
public:
    virtual void intercept(RpcContext &ctx, RpcFilterChain &chain) = 0;
    virtual ~RpcFilter() {}
};
