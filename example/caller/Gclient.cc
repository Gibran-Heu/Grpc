#include <atomic>
#include <thread>
#include <chrono>
#include <vector>
#include <mutex>
#include <algorithm>

#include "user.pb.h"
#include "RpcApplication.h"
#include "RpcChannel.h"
#include "RpcController.h"
#include "RpcLogger.h"

void send_request(int thread_id, std::atomic<int> &success_count,
                  std::atomic<int> &fail_count, int requests_per_thread,
                  std::vector<int64_t> &latencies, std::mutex &lat_mutex)
{
    // RpcChannel 生命周期由 unique_ptr 管理，函数结束自动释放
    auto channel = std::make_unique<RpcChannel>(false);
    Grpc::UserServiceRpc_Stub stub(channel.get());

    Grpc::LoginRequest request;
    request.set_name("zhangsan");
    request.set_pwd("123456");

    Grpc::LoginResponse response;
    RpcController controller;

    // 线程本地缓存，批量 push 减少锁竞争
    std::vector<int64_t> local_latencies;
    local_latencies.reserve(requests_per_thread);

    for (int i = 0; i < requests_per_thread; i++)
    {
        controller.Reset(); // 每次循环重置，避免上次错误状态残留
        response.Clear();   // 清空上次响应

        auto req_start = std::chrono::high_resolution_clock::now();
        stub.Login(&controller, &request, &response, nullptr);
        auto req_end = std::chrono::high_resolution_clock::now();

        // 单次请求耗时，单位微秒（µs）
        int64_t us = std::chrono::duration_cast<std::chrono::microseconds>(
                         req_end - req_start)
                         .count();
        local_latencies.push_back(us);

        if (controller.Failed())
        {
            RpcLogger::Error("rpc call failed: %s", controller.ErrorText().c_str());
            fail_count++;
        }
        else
        {
            RpcLogger::Info("rpc login success: %d", response.success());
            success_count++;
        }
    }

    // 线程结束时一次性合并，降低锁竞争频率
    std::lock_guard<std::mutex> lock(lat_mutex);
    latencies.insert(latencies.end(), local_latencies.begin(), local_latencies.end());
}

int main(int argc, char **argv)
{
    RpcApplication::Init(argc, argv);

    const int thread_count = 100;         // 并发线程数
    const int requests_per_thread = 5000; // 每线程请求次数，总计 50万次

    std::vector<std::thread> threads;
    std::atomic<int> success_count(0);
    std::atomic<int> fail_count(0);

    // 预分配容量，避免运行时频繁扩容
    std::vector<int64_t> latencies;
    latencies.reserve(thread_count * requests_per_thread);
    std::mutex lat_mutex;

    auto start = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < thread_count; i++)
    {
        threads.emplace_back(send_request, i,
                             std::ref(success_count),
                             std::ref(fail_count),
                             requests_per_thread,
                             std::ref(latencies),
                             std::ref(lat_mutex));
    }
    for (auto &t : threads)
        t.join();

    auto end = std::chrono::high_resolution_clock::now();
    double elapsed = std::chrono::duration<double>(end - start).count();

    // 排序后取分位数
    std::sort(latencies.begin(), latencies.end());
    size_t n = latencies.size();
    int64_t p50 = latencies[n * 50 / 100];
    int64_t p99 = latencies[n * 99 / 100];
    int64_t p999 = latencies[n * 999 / 1000];
    /*
    RpcLogger::Info("total:   %d", thread_count * requests_per_thread);
    RpcLogger::Info("success: %d", success_count.load());
    RpcLogger::Info("fail:    %d", fail_count.load());
    RpcLogger::Info("elapsed: %.2f s", elapsed);
    RpcLogger::Info("QPS:     %.0f", (thread_count * requests_per_thread) / elapsed);
    RpcLogger::Info("P50:     %lld us", (long long)p50);
    RpcLogger::Info("P99:     %lld us", (long long)p99);
    RpcLogger::Info("P999:    %lld us", (long long)p999);
    */

    // 统计结果直接写 stdout，不受 glog 日志级别控制
    printf("\n========== Benchmark Result ==========\n");
    printf("total:   %d\n", thread_count * requests_per_thread);
    printf("success: %d\n", success_count.load());
    printf("fail:    %d\n", fail_count.load());
    printf("elapsed: %.2f s\n", elapsed);
    printf("QPS:     %.0f\n", (thread_count * requests_per_thread) / elapsed);
    printf("P50:     %lld us\n", (long long)p50);
    printf("P99:     %lld us\n", (long long)p99);
    printf("P999:    %lld us\n", (long long)p999);
    printf("======================================\n");

    return 0;
}