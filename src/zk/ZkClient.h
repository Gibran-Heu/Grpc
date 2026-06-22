#pragma once

#include <zookeeper/zookeeper.h>
#include <string>
#include <mutex>
#include <condition_variable>
#include <functional>

class ZkClient
{
public:
    ZkClient();
    ~ZkClient();

    void Start();
    void Create(const char *path, const char *data, int datalen, int state = 0);
    std::string GetData(const char *path);

    // 设置 session 过期后的重连回调（由 RpcProvider 注入，重连后重新注册节点）
    void SetReconnectCallback(std::function<void()> cb) { m_reconnect_cb = cb; }

    // ZK session 过期时调用：关闭旧句柄 → 重建 session → 调用重连回调
    void Reconnect();

private:
    // 实际建立 ZK 连接，Start() 和 Reconnect() 共用
    void Connect();

    zhandle_t *m_zhandle;

    // 连接状态：从全局变量移入成员，多个 ZkClient 对象互不干扰
    bool m_connected;
    std::mutex m_cv_mutex;
    std::condition_variable m_cv;

    // session 过期后的重连回调，由外部（RpcProvider）注入
    std::function<void()> m_reconnect_cb;

    // watcher_global 需要访问私有成员，声明为友元
    friend void watcher_global(zhandle_t *, int, int, const char *, void *);
};
