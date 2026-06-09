#include <cstring>
#include <arpa/inet.h>

#include "RpcLogger.h"
#include "RpcProvider.h"
#include "Rpcheader.pb.h"
#include "RpcApplication.h"

// 必须在 Run() 之前完成所有注册；Run() 进入 EventLoop 后 service_map_ 转为只读
void RpcProvider::NotifyService(google::protobuf::Service *service)
{
    ServiceInfo service_info;

    // 通过反射拿到服务和方法的元信息，避免框架层对具体业务类型产生依赖
    const google::protobuf::ServiceDescriptor *pServiceDesc = service->GetDescriptor();
    std::string service_name = pServiceDesc->name();

    int method_cnt = pServiceDesc->method_count();
    for (int i = 0; i < method_cnt; i++)
    {
        const google::protobuf::MethodDescriptor *pMethodDesc = pServiceDesc->method(i);
        std::string method_name = pMethodDesc->name();
        service_info.method_map_[method_name] = pMethodDesc;
        RpcLogger::Info("load rpc method name: " + method_name);
    }
    service_info.service_ = service;
    service_map_[service_name] = service_info;
    RpcLogger::Info("load rpc service name: " + service_name);
}

void RpcProvider::Run()
{
    std::string ip = RpcApplication::GetInstance().GetConfig().Load("rpcserverip");
    uint16_t port = static_cast<uint16_t>(atoi(RpcApplication::GetInstance().GetConfig().Load("rpcserverport").c_str()));

    muduo::net::InetAddress address(ip, port);
    auto server = std::make_shared<muduo::net::TcpServer>(&event_loop_, address, "RpcProvider");

    server->setConnectionCallback(std::bind(&RpcProvider::OnConnection, this, std::placeholders::_1));
    server->setMessageCallback(std::bind(&RpcProvider::OnMessage, this,
                                         std::placeholders::_1,
                                         std::placeholders::_2,
                                         std::placeholders::_3));
    server->setThreadNum(4);

    // ZooKeeper注册
    ZkClient zkCli;
    zkCli.Start();

    // 遍历所有服务，注册服务节点（永久）和方法节点（临时）到 ZooKeeper
    for (auto &sp : service_map_)
    {
        // 服务名目录节点，永久存在，例如 "/UserServiceRpc"
        std::string service_path = "/" + sp.first;
        zkCli.Create(service_path.c_str(), nullptr, 0);

        // 每个方法对应一个临时节点，值为 "ip:port"，服务下线后自动删除
        for (auto &mp : sp.second.method_map_)
        {
            std::string method_path = service_path + "/" + mp.first; // "/UserServiceRpc/Login"
            char method_path_data[128] = {0};
            sprintf(method_path_data, "%s:%d", ip.c_str(), port); // "127.0.0.1:8080"
            zkCli.Create(method_path.c_str(), method_path_data, strlen(method_path_data), ZOO_EPHEMERAL);
        }
    }

    // 打印日志
    RpcLogger::Info("RpcProvider start service at ip: " + ip + " port: " + std::to_string(port));

    server->start();
    event_loop_.loop(); // 进入事件循环
}

void RpcProvider::OnConnection(const muduo::net::TcpConnectionPtr &conn)
{
    if (!conn->connected())
    {
        conn->shutdown();
    }
}

// 每次收到数据都会触发；
void RpcProvider::OnMessage(const muduo::net::TcpConnectionPtr &conn, muduo::net::Buffer *buffer, muduo::Timestamp receive_time)
{
    while (buffer->readableBytes() >= 4)
    {
        // 读 total_len
        uint32_t total_len = 0;
        std::memcpy(&total_len, buffer->peek(), 4);
        total_len = ntohl(total_len);

        // 数据不完整
        if (buffer->readableBytes() < 4 + total_len)
        {
            break;
        }
        buffer->retrieve(4); // 消耗掉 total_len 字段

        // 读 header_len
        uint32_t header_len = 0;
        std::memcpy(&header_len, buffer->peek(), 4);
        header_len = ntohl(header_len);
        buffer->retrieve(4); // 消耗掉 header_len 字段

        // 读 header 字符串和 args 字符串
        // header
        std::string rpc_header_str(buffer->peek(), header_len);
        buffer->retrieve(header_len);
        // args
        uint32_t args_size = total_len - 4 - header_len;
        std::string args_str(buffer->peek(), args_size);
        buffer->retrieve(args_size);

        // ParseFromString 解析 header
        Grpc::RpcHeader rpc_header;
        // 解析失败
        if (!rpc_header.ParseFromString(rpc_header_str))
        {
            RpcLogger::Error("rpc header parse error");
            return;
        }
        std::string service_name = rpc_header.service_name();
        std::string method_name = rpc_header.method_name();

        // 查 service_map_
        // 查服务
        auto it = service_map_.find(service_name);
        if (it == service_map_.end())
        {
            RpcLogger::Error(service_name + " is not exist!");
            return;
        }

        // 查方法
        auto mit = it->second.method_map_.find(method_name);
        if (mit == it->second.method_map_.end())
        {
            RpcLogger::Error(service_name + "." + method_name + " is not exist!");
            return;
        }

        // 取出 service 对象和 method 描述符
        google::protobuf::Service *service = it->second.service_;
        const google::protobuf::MethodDescriptor *method = mit->second;

        // 反射创建 request/response，解析 args
        google::protobuf::Message *request = service->GetRequestPrototype(method).New();
        if (!request->ParseFromString(args_str))
        {
            RpcLogger::Error("request parse error");
            return;
        }
        google::protobuf::Message *response = service->GetResponsePrototype(method).New();

        // NewCallback + CallMethod
        google::protobuf::Closure *done = google::protobuf::NewCallback<RpcProvider,
                                                                        const muduo::net::TcpConnectionPtr &,
                                                                        google::protobuf::Message *>(this, // 绑定的对象
                                                                                                     &RpcProvider::SendRpcResponse,
                                                                                                     conn, response);
        service->CallMethod(method, nullptr, request, response, done);
    }
}

void RpcProvider::SendRpcResponse(const muduo::net::TcpConnectionPtr &conn, google::protobuf::Message *response)
{
    // 发送RPC响应给客户端
    std::string response_str;
    if (response->SerializeToString(&response_str))
    {
        uint32_t len = response_str.size();
        uint32_t net_len = htonl(len);

        std::string send_buf;
        send_buf.resize(4 + len);

        std::memcpy(&send_buf[0], &net_len, 4);
        std::memcpy(&send_buf[4], response_str.data(), len);

        conn->send(send_buf);
    }
    else
    {
        RpcLogger::Error("serialize response error!");
    }
}

RpcProvider::~RpcProvider()
{
    event_loop_.quit();
}