#include <cstdlib>
#include <iostream>
#include <mutex>
#include <unistd.h>

#include "include/RpcApplication.h"
#include "include/RpcConfig.h"

RpcConfig RpcApplication::m_config;
RpcApplication *RpcApplication::m_application = nullptr;
std::mutex RpcApplication::m_mutex;

void RpcApplication::Init(int argc, char **argv)
{
  int o;
  std::string config_file;
  while (-1 != (o = getopt(argc, argv, "i:")))
  {
    switch (o)
    {
    case 'i': // 传了 -i xxx
      config_file = optarg;
      break;
    case '?': // 传了不认识的参数，比如 -x
      std::cout << "格式: command -i <配置文件路径>" << std::endl;
      exit(EXIT_FAILURE);
    case ':': // 传了 -i 但没有跟值
      std::cout << "格式: command -i <配置文件路径>" << std::endl;
      exit(EXIT_FAILURE);
    default:
      break;
    }
  }
  m_config.LoadConfigFile(config_file.c_str());
}

RpcApplication &RpcApplication::GetInstance()
{
  std::lock_guard<std::mutex> lock(m_mutex);
  if (m_application == nullptr)
  {
    m_application = new RpcApplication();
    atexit(deleteInstance);
  }
  return *m_application;
}

void RpcApplication::deleteInstance()
{
  if (m_application != nullptr)
  {
    delete m_application;
    m_application = nullptr;
  }
}

RpcConfig &RpcApplication::GetConfig() { return m_config; }