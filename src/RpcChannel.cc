#include <mutex>
#include <vector>
#include <cstring>
#include <ctime>
#include <thread>
#include <chrono>
#include <errno.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/time.h>
#include <arpa/inet.h>

#include "RpcChannel.h"
#include "ZkClient.h"
#include "RpcApplication.h"
#include "RpcController.h"
#include "RpcLogger.h"
#include "ConnectionPool.h"
#include "RpcFilters.h"
#include "RpcFilterChain.h"

std::mutex g_data_mutx; // 保护 ZK 查询的全局锁

// 构造函数：连接池模式下不需要立即连接，connectNow 参数保留但忽略
RpcChannel::RpcChannel(bool connectNow) : m_idx(0)
{
    (void)connectNow; // 连接由连接池管理，此参数已废弃
}

ssize_t RpcChannel::recv_exact(int fd, char *buf, size_t size)
{
    size_t total_read = 0;
    while (total_read < size)
    {
        ssize_t ret = recv(fd, buf + total_read, size - total_read, 0);
        if (ret == 0)
            return 0; // 对端关闭
        if (ret == -1)
        {
            if (errno == EINTR)
                continue; // 被信号中断，重试
            return -1;
        }
        total_read += ret;
    }
    return total_read;
}

std::string RpcChannel::QueryServiceHost(ZkClient *zkclient,
                                         const std::string &service_name,
                                         const std::string &method_name,
                                         int &idx)
{
    std::string method_path = "/" + service_name + "/" + method_name;
    RpcLogger::Info("query service host, method_path:%s", method_path.c_str());

    std::unique_lock<std::mutex> lock(g_data_mutx);
    std::string host_data = zkclient->GetData(method_path.c_str());
    lock.unlock();

    if (host_data == "")
    {
        RpcLogger::Error("%s is not exist!", method_path.c_str());
        return " ";
    }

    idx = host_data.find(":");
    if (idx == -1)
    {
        RpcLogger::Error("%s address is invalid!", method_path.c_str());
        return " ";
    }

    return host_data;
}

void RpcChannel::CallMethod(const google::protobuf::MethodDescriptor *method,
                            google::protobuf::RpcController *controller,
                            const google::protobuf::Message *request,
                            google::protobuf::Message *response,
                            google::protobuf::Closure *done)
{
    // ZK 服务发现：只在第一次调用时查询（service_name 为空表示还没查过）
    if (service_name.empty())
    {
        const google::protobuf::ServiceDescriptor *sd = method->service();
        service_name = sd->name();
        method_name = method->name();

        ZkClient zkCli;
        zkCli.Start();
        std::string host_data = QueryServiceHost(&zkCli, service_name, method_name, m_idx);
        m_ip = host_data.substr(0, m_idx);
        m_port = atoi(host_data.substr(m_idx + 1, host_data.size() - m_idx).c_str());
        RpcLogger::Info("ip:%s, port:%d", m_ip.c_str(), m_port);
    }

    ConnectionPool *pool = ConnectionPoolManager::GetInstance().GetPool(m_ip, m_port);

    RpcContext ctx;
    ctx.service_name = service_name;
    ctx.method_name  = method_name;
    ctx.request      = request;
    ctx.response     = response;
    ctx.controller   = dynamic_cast<RpcController *>(controller);
    ctx.pool         = pool;

    RpcFilterChain chain;
    chain.add(new LogFilter());
    chain.add(new TimeoutRetryFilter());
    chain.execute(ctx);
}
