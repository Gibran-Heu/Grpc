#include "user.pb.h"
#include "RpcApplication.h"
#include "RpcProvider.h"
#include "RpcLogger.h"

class UserService : public Grpc::UserServiceRpc
{
public:
    // 本地业务方法
    bool Login(const std::string &name, const std::string &pwd);
    bool Register(uint32_t id, const std::string &name, const std::string &pwd);

    // RPC 框架调用的重写方法
    void Login(::google::protobuf::RpcController *controller,
               const ::Grpc::LoginRequest *request,
               ::Grpc::LoginResponse *response,
               ::google::protobuf::Closure *done) override;

    void Register(::google::protobuf::RpcController *controller,
                  const ::Grpc::RegisterRequest *request,
                  ::Grpc::RegisterResponse *response,
                  ::google::protobuf::Closure *done) override;
};

bool UserService::Login(const std::string &name, const std::string &pwd)
{
    RpcLogger::Info("local Login: name=%s, pwd=%s", name.c_str(), pwd.c_str());
    // 模拟业务：实际应查数据库验证
    return true;
}

void UserService::Login(::google::protobuf::RpcController *controller,
                        const ::Grpc::LoginRequest *request,
                        ::Grpc::LoginResponse *response,
                        ::google::protobuf::Closure *done)
{
    // 1. 取参数
    const std::string &name = request->name();
    const std::string &pwd = request->pwd();

    // 2. 调本地业务
    bool result = Login(name, pwd);
    // 3. 写 response
    Grpc::ResultCode *code = response->mutable_result();
    code->set_errcode(0);
    code->set_errmsg("");
    response->set_success(result);

    // 4. 框架回调，触发序列化发送
    done->Run();
}

bool UserService::Register(uint32_t id, const std::string &name, const std::string &pwd)
{
    RpcLogger::Info("local Register: id=%u, name=%s", id, name.c_str());
    return true;
}

void UserService::Register(::google::protobuf::RpcController *controller,
                           const ::Grpc::RegisterRequest *request,
                           ::Grpc::RegisterResponse *response,
                           ::google::protobuf::Closure *done)
{
    uint32_t id = request->id();
    const std::string &name = request->name();
    const std::string &pwd = request->pwd();

    bool result = Register(id, name, pwd);

    Grpc::ResultCode *code = response->mutable_result();
    code->set_errcode(0);
    code->set_errmsg("");
    response->set_success(result);

    done->Run();
}

int main(int argc, char **argv)
{
    RpcApplication::Init(argc, argv);

    UserService service;
    RpcProvider provider;
    provider.NotifyService(&service);
    provider.Run();

    return 0;
}