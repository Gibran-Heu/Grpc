#include <cstdlib>
#include <cerrno>
#include <arpa/inet.h>
#include <unistd.h>
#include "RpcFilters.h"
#include "Rpcheader.pb.h"

// recv_exact：循环接收直到读满 size 字节，被信号中断时自动重试
// 返回实际读取字节数；返回 0 表示对端关闭，返回 -1 表示错误（errno 已设置）
static ssize_t recv_exact(int fd, char *buf, size_t size)
{
    size_t total = 0;
    while (total < size)
    {
        ssize_t ret = recv(fd, buf + total, size - total, 0);
        if (ret == 0) return 0;
        if (ret == -1)
        {
            if (errno == EINTR) continue;
            return -1;
        }
        total += ret;
    }
    return total;
}

void LogFilter::intercept(RpcContext &ctx, RpcFilterChain &chain)
{

    RpcLogger::Info("rpc call start: %s.%s", ctx.service_name.c_str(), ctx.method_name.c_str());

    chain.proceed(ctx);

    if (ctx.controller->Failed())
        RpcLogger::Warn("rpc call failed: %s.%s, reason: %s",
                        ctx.service_name.c_str(), ctx.method_name.c_str(),
                        ctx.controller->ErrorText().c_str());
    else
        RpcLogger::Info("rpc call success: %s.%s", ctx.service_name.c_str(), ctx.method_name.c_str());
}

void TimeoutRetryFilter::intercept(RpcContext &ctx, RpcFilterChain &chain)
{
    const int max_retries = 3;
    int delay_ms = 100;
    for (int attempt = 0; attempt < max_retries; attempt++)
    {
        if (attempt > 0)
        {
            int jitter = rand() % (delay_ms / 2);
            std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms + jitter));
            delay_ms *= 2;
        }

        int clientfd = ctx.pool->borrow(3000);
        if (clientfd == -1)
        {
            RpcLogger::Warn("attempt %d: borrow timeout, retrying...", attempt + 1);
            continue;
        }

        RpcLogger::Info("attempt %d: borrow fd:%d", attempt + 1, clientfd);
        struct timeval tv;
        tv.tv_sec = 3; tv.tv_usec = 0;
        setsockopt(clientfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

        // 序列化请求参数（不可重试）
        std::string args_str;
        if (!ctx.request->SerializeToString(&args_str))
        {
            ctx.pool->release(clientfd, false);
            ctx.controller->SetFailed("serialize request error");
            return;
        }

        // 构建协议头并打包
        Grpc::RpcHeader rpc_header;
        rpc_header.set_service_name(ctx.service_name);
        rpc_header.set_method_name(ctx.method_name);
        rpc_header.set_args_size(args_str.size());

        std::string rpc_header_str;
        if (!rpc_header.SerializeToString(&rpc_header_str))
        {
            ctx.pool->release(clientfd, false);
            ctx.controller->SetFailed("serialize rpc header error");
            return;
        }

        uint32_t header_size = rpc_header_str.size();
        uint32_t total_len = 4 + header_size + args_str.size();
        uint32_t net_total_len = htonl(total_len);
        uint32_t net_header_len = htonl(header_size);

        std::string send_rpc_str;
        send_rpc_str.reserve(4 + 4 + header_size + args_str.size());
        send_rpc_str.append((char *)&net_total_len, 4);
        send_rpc_str.append((char *)&net_header_len, 4);
        send_rpc_str.append(rpc_header_str);
        send_rpc_str.append(args_str);

        if (-1 == send(clientfd, send_rpc_str.c_str(), send_rpc_str.size(), 0))
        {
            ctx.pool->release(clientfd, false);
            RpcLogger::Warn("attempt %d: send error, retrying...", attempt + 1);
            continue;
        }

        uint32_t response_len = 0;
        if (recv_exact(clientfd, (char *)&response_len, 4) != 4)
        {
            ctx.pool->release(clientfd, false);
            RpcLogger::Warn("attempt %d: recv_len %s, retrying...", attempt + 1,
                            (errno == EAGAIN || errno == EWOULDBLOCK) ? "timeout" : "error");
            continue;
        }
        response_len = ntohl(response_len);

        std::vector<char> recv_buf(response_len);
        if (recv_exact(clientfd, recv_buf.data(), response_len) != (ssize_t)response_len)
        {
            ctx.pool->release(clientfd, false);
            RpcLogger::Warn("attempt %d: recv_body %s, retrying...", attempt + 1,
                            (errno == EAGAIN || errno == EWOULDBLOCK) ? "timeout" : "error");
            continue;
        }

        if (!ctx.response->ParseFromArray(recv_buf.data(), response_len))
        {
            ctx.pool->release(clientfd, false);
            ctx.controller->SetFailed("parse response error");
            return;
        }

        ctx.pool->release(clientfd, true);
        return;
    }

    ctx.controller->SetFailed("rpc failed after 3 retries");
}
