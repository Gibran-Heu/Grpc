#include "RpcFilterChain.h"

//注册
void RpcFilterChain::add(RpcFilter *filter)
{
    filters_.push_back(filter);
}
//启动
void RpcFilterChain::execute(RpcContext &ctx)
{
    index_ = 0;   
    proceed(ctx); 
}
//推进
void RpcFilterChain::proceed(RpcContext &ctx)
{
    if (index_ < filters_.size())
    {
        RpcFilter *f = filters_[index_++];
        f->intercept(ctx, *this);
    }
}




