#pragma once

#include <google/protobuf/service.h>
#include <google/protobuf/descriptor.h>
#include <muduo/net/TcpServer.h>
#include <muduo/net/EventLoop.h>
#include <muduo/net/InetAddress.h>
#include <muduo/net/TcpConnection.h>
#include <functional>
#include <string>
#include <unordered_map>

#include "ZkClient.h"

class RpcProvider
{
public:
    // 必须在 Run() 之前完成所有注册
    void NotifyService(google::protobuf::Service *service);

    ~RpcProvider();

    // 阻塞调用，进入 muduo EventLoop 后不返回
    void Run();

private:
    muduo::net::EventLoop event_loop_;

    struct ServiceInfo
    {
        google::protobuf::Service *service_; // 不持有所有权，生命周期由调用方保证
        std::unordered_map<std::string, const google::protobuf::MethodDescriptor *> method_map_;
    };

    // NotifyService() 写入，Run() 之后只读，无需加锁
    std::unordered_map<std::string, ServiceInfo> service_map_;

    // ZkClient 持久持有（Run() 期间一直存活），session 过期重连后需要重新注册节点
    ZkClient zkCli_;

    // ip:port 缓存，RegisterZkNodes() 重连后重新注册时用
    std::string m_ip_;
    uint16_t    m_port_ = 0;

    // 将 ZK 节点注册逻辑抽成独立函数，供 Run() 首次调用 和 session 过期后重连回调复用
    void RegisterZkNodes();

    void OnConnection(const muduo::net::TcpConnectionPtr &conn);

    void OnMessage(const muduo::net::TcpConnectionPtr &conn,
                   muduo::net::Buffer *buffer,
                   muduo::Timestamp receive_time);

    // 由 Protobuf done 回调触发，序列化 response 后发回客户端
    void SendRpcResponse(const muduo::net::TcpConnectionPtr &conn,
                         google::protobuf::Message *response);
};
