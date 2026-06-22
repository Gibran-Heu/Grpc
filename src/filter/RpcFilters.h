#pragma once

#include <vector>
#include <thread>
#include <chrono>
#include <cerrno>
#include <sys/socket.h>
#include <sys/time.h>
#include "RpcFilter.h"
#include "RpcFilterChain.h"
#include "RpcLogger.h"

class LogFilter : public RpcFilter {
public:
    void intercept(RpcContext &ctx, RpcFilterChain &chain) override;
};

class TimeoutRetryFilter : public RpcFilter {
public:
    void intercept(RpcContext &ctx, RpcFilterChain &chain) override;
};
