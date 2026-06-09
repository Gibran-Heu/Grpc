#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <arpa/inet.h>

#include "ConnectionPool.h"
#include "RpcLogger.h"

int ConnectionPool::createConn()
{
    int clientfd = socket(AF_INET, SOCK_STREAM, 0);
    if (-1 == clientfd)
    {
        char errtxt[512] = {0};
        strerror_r(errno, errtxt, sizeof(errtxt));
        RpcLogger::Error("socket error:%s", errtxt);
        return -1;
    }

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(m_port);
    server_addr.sin_addr.s_addr = inet_addr(m_ip.c_str()); // string → const char*

    if (connect(clientfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1)
    {
        char errtxt[512] = {0};
        strerror_r(errno, errtxt, sizeof(errtxt));
        RpcLogger::Error("connect error:%s", errtxt);
        close(clientfd);
        return -1;
    }

    return clientfd;
}

int ConnectionPool::borrow(int timeout_ms)
{
    std::unique_lock<std::mutex> lock(m_mutex);

    // 计算超时截止时间
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms); // 单调时钟

    while (m_idle_conns.empty() && m_cur_size >= m_max_size) // 没有空闲连接&&不能新建连接
    {
        if (m_cv.wait_until(lock, deadline) == std::cv_status::timeout)
            return -1; // 超时
    }

    int fd = -1;
    if (!m_idle_conns.empty())
    {
        fd = m_idle_conns.front();
        m_idle_conns.pop();
        return fd;
    }

    fd = createConn();
    if (fd == -1)
        return -1;

    m_cur_size++; // 活跃数+1
    return fd;
}

void ConnectionPool::release(int fd, bool is_ok)
{
    std::unique_lock<std::mutex> lock(m_mutex);
    if (is_ok)
    {
        m_idle_conns.push(fd);
    }
    else
    {
        close(fd);
        m_cur_size--;
    }
    m_cv.notify_one();
}

ConnectionPoolManager &ConnectionPoolManager::GetInstance()
{
    static ConnectionPoolManager instance;
    return instance;
}

ConnectionPool *ConnectionPoolManager::GetPool(const std::string &ip, uint16_t port, int pool_size)
{
    std::string key = ip + ":" + std::to_string(port); 

    std::lock_guard<std::mutex> lock(m_map_mutex);
    
    if (m_pools.find(key) == m_pools.end())
    {
        m_pools[key] = std::make_unique<ConnectionPool>(ip, port, pool_size);
    }
    return m_pools[key].get();
}

ConnectionPool::~ConnectionPool()
{
    while (!m_idle_conns.empty())
    {
        close(m_idle_conns.front());
        m_idle_conns.pop();
    }
}