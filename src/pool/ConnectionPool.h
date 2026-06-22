#pragma once

#include <queue>
#include <mutex>
#include <string>
#include <memory>
#include <unordered_map>
#include <condition_variable>

class ConnectionPool
{
public:
    ConnectionPool(const std::string &ip, uint16_t port, int max_size) : m_ip(ip), m_port(port), m_max_size(max_size) {};
    ~ConnectionPool();

    int borrow(int timeout_ms);
    void release(int fd, bool is_ok);

private:
    int createConn();

    std::string m_ip;
    uint16_t m_port;
    int m_max_size;
    int m_cur_size = 0;

    std::queue<int> m_idle_conns;
    std::mutex m_mutex;
    std::condition_variable m_cv;
};

class ConnectionPoolManager
{
public:
    static ConnectionPoolManager &GetInstance();
    ConnectionPool *GetPool(const std::string &ip, uint16_t port, int pool_size = 8);

private:
    ConnectionPoolManager() = default;
    ~ConnectionPoolManager() = default;
    ConnectionPoolManager(const ConnectionPoolManager &) = delete;
    ConnectionPoolManager &operator=(const ConnectionPoolManager &) = delete;

    std::mutex m_map_mutex;
    std::unordered_map<std::string, std::unique_ptr<ConnectionPool>> m_pools;
};
