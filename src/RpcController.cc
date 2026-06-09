#include "include/RpcController.h"

RpcController::RpcController() : m_failed(false) {}

void RpcController::Reset()
{
  m_failed = false;
  m_errorText.clear();
}
bool RpcController::Failed() const { return m_failed; }

std::string RpcController::ErrorText() const { return m_errorText; }

void RpcController::SetFailed(const std::string &reason)
{
    m_failed = true;
    m_errorText = reason;
}
