#pragma once

#include <string>
#include <cstdint>
#include <google/protobuf/service.h>

#include "ZkClient.h"
#include "ConnectionPool.h"

class RpcChannel : public google::protobuf::RpcChannel
{
public:
    RpcChannel(bool connectNow);
    virtual ~RpcChannel() = default; // fd 由连接池管理，无需手动 close

    void CallMethod(const google::protobuf::MethodDescriptor *method,
                    google::protobuf::RpcController *controller,
                    const google::protobuf::Message *request,
                    google::protobuf::Message *response,
                    google::protobuf::Closure *done) override;

private:
    std::string m_ip;
    uint16_t    m_port;
    int         m_idx;           // 用于划分服务器 ip 和 port 的下标
    std::string service_name;
    std::string method_name;

    std::string QueryServiceHost(ZkClient *zkClient,
                                 const std::string &service_name,
                                 const std::string &method_name,
                                 int &isx);

    ssize_t recv_exact(int fd, char *buf, size_t size);
};
