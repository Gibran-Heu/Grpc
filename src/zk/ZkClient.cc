#include "ZkClient.h"
#include "RpcApplication.h"
#include "RpcLogger.h"

void watcher_global(zhandle_t *zh, int type, int state, const char *path, void *watcherCtx)
{
    ZkClient *client = static_cast<ZkClient *>(watcherCtx);

    if (type == ZOO_SESSION_EVENT)
    {
        if (state == ZOO_CONNECTED_STATE)
        {
            std::lock_guard<std::mutex> lock(client->m_cv_mutex);
            client->m_connected = true;
        }
        else if (state == ZOO_EXPIRED_SESSION_STATE)
        {
            // session 过期：旧句柄失效，重建 session 并重新注册节点
            RpcLogger::Warn("ZK session expired, reconnecting...");
            client->Reconnect();
            return;
        }
    }
    client->m_cv.notify_all();
}

ZkClient::ZkClient() : m_zhandle(nullptr), m_connected(false) {}

ZkClient::~ZkClient()
{
    if (m_zhandle != nullptr)
    {
        zookeeper_close(m_zhandle);
        m_zhandle = nullptr;
    }
}

void ZkClient::Connect()
{
    std::string host = RpcApplication::GetInstance().GetConfig().Load("zookeeperip");
    std::string port = RpcApplication::GetInstance().GetConfig().Load("zookeeperport");
    std::string connstr = host + ":" + port;

    m_zhandle = zookeeper_init(connstr.c_str(), watcher_global, 6000, nullptr, this, 0);
    if (m_zhandle == nullptr)
    {
        RpcLogger::Error("zookeeper_init error");
        exit(EXIT_FAILURE);
    }

    std::unique_lock<std::mutex> lock(m_cv_mutex);
    m_cv.wait(lock, [this] { return m_connected; });
    RpcLogger::Info("zookeeper connect success");
}

void ZkClient::Start()
{
    Connect();
}

void ZkClient::Reconnect()
{
    if (m_zhandle != nullptr)
    {
        zookeeper_close(m_zhandle);
        m_zhandle = nullptr;
    }

    {
        std::lock_guard<std::mutex> lock(m_cv_mutex);
        m_connected = false;
    }

    RpcLogger::Info("ZK reconnecting...");
    Connect();
    RpcLogger::Info("ZK reconnect success");

    if (m_reconnect_cb)
        m_reconnect_cb();
}

void ZkClient::Create(const char *path, const char *data, int datalen, int state)
{
    char path_buffer[128];
    int bufferlen = sizeof(path_buffer);

    int flag = zoo_exists(m_zhandle, path, 0, nullptr);
    if (flag == ZNONODE)
    {
        flag = zoo_create(m_zhandle, path, data, datalen,
                          &ZOO_OPEN_ACL_UNSAFE, state, path_buffer, bufferlen);
        if (flag == ZOK)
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
