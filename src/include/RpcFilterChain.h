#pragma once

#include <vector>
#include <cstddef>
#include "RpcFilter.h"

class RpcFilterChain
{
public:
    void add(RpcFilter *filter);
    void execute(RpcContext &ctx); // 每次调用重置 index_，可重入
    void proceed(RpcContext &ctx); // 只能在 RpcFilter::intercept 内调用

private:
    std::vector<RpcFilter *> filters_;
    size_t index_;
};
