#include "ZkClient.h"
#include "RpcApplication.h"
#include "RpcLogger.h"
#include <mutex>
#include <condition_variable>

std::mutex cv_mutex;        // 全局锁，保护 is_connected 的线程安全
std::condition_variable cv; // 条件变量，用于主线程等待连接完成
bool is_connected = false;  // 标记 ZooKeeper 是否连接成功

// 全局 watcher 回调，由 ZK 后台线程调用
void watcher_global(zhandle_t *zh, int type, int state, const char *path, void *watcherCtx)
{
    if (type == ZOO_SESSION_EVENT)
    { // 会话级别事件
        if (state == ZOO_CONNECTED_STATE)
        { // 连接成功
            std::lock_guard<std::mutex> lock(cv_mutex);
            is_connected = true;
        }
    }
    cv.notify_all(); // 通知主线程去检查条件
}

ZkClient::ZkClient() : m_zhandle(nullptr) {}

ZkClient::~ZkClient()
{
    if (m_zhandle != nullptr)
    {
        zookeeper_close(m_zhandle);
    }
}

// 启动并连接 ZK 服务器
void ZkClient::Start()
{
    std::string host = RpcApplication::GetInstance().GetConfig().Load("zookeeperip");
    std::string port = RpcApplication::GetInstance().GetConfig().Load("zookeeperport");
    std::string connstr = host + ":" + port;

    m_zhandle = zookeeper_init(connstr.c_str(), watcher_global, 6000, nullptr, nullptr, 0);
    if (m_zhandle == nullptr)
    {
        RpcLogger::Error("zookeeper_init error");
        exit(EXIT_FAILURE);
    }

    std::unique_lock<std::mutex> lock(cv_mutex);
    cv.wait(lock, []
            { return is_connected; });
    RpcLogger::Info("zookeeper_init success");
}

void ZkClient::Create(const char *path, const char *data, int datalen, int state)
{
    char path_buffer[128];
    int bufferlen = sizeof(path_buffer);

    int flag = zoo_exists(m_zhandle, path, 0, nullptr);
    // 只在节点不存在的时候创建
    if (flag == ZNONODE) // 节点不存在
    {
        flag = zoo_create(m_zhandle, path, data, datalen,
                          &ZOO_OPEN_ACL_UNSAFE, state, path_buffer, bufferlen);
        if (flag == ZOK) // 操作成功
        {
            RpcLogger::Info(std::string("znode create success, path: ") + path);
        }
        else
        {
            RpcLogger::Error(std::string("znode create failed, path: ") + path);
            exit(EXIT_FAILURE);
        }
    }
}

std::string ZkClient::GetData(const char *path)
{
    char buffer[128];
    int bufferlen = sizeof(buffer);
    int flag = zoo_get(m_zhandle, path, 0, buffer, &bufferlen, nullptr);
    if (flag == ZOK)
    {
        RpcLogger::Info(std::string("znode get success, path: ") + path + ", value: " + buffer);
        return buffer;
    }
    else
    {
        RpcLogger::Error(std::string("znode get failed, path: ") + path);
        return "";
    }
}