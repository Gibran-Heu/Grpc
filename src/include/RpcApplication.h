#pragma once

#include <mutex>

#include "RpcConfig.h"

class RpcApplication
{

public:
  static void Init(int argc, char **argv);
  static RpcApplication &GetInstance();
  static void deleteInstance();
  static RpcConfig &GetConfig();

private:
  static RpcConfig m_config;
  static RpcApplication *m_application;
  static std::mutex m_mutex;

  RpcApplication() {}
  ~RpcApplication() {}
  RpcApplication(const RpcApplication &) = delete;
  RpcApplication(RpcApplication &&) = delete;
};