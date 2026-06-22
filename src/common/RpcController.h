#pragma once

#include <google/protobuf/service.h>
#include <string>

class RpcController : public google::protobuf::RpcController
{
public:
  RpcController();
  void Reset() override;
  bool Failed() const override;
  std::string ErrorText() const override;
  void SetFailed(const std::string &reason) override;

  void StartCancel() override {}
  bool IsCanceled() const override { return false; }
  void NotifyOnCancel(google::protobuf::Closure *) override {}

private:
  bool m_failed;
  std::string m_errorText;
};
