#pragma once

#include <glog/logging.h>
#include <string>
#include <cstdio>
#include <cstdarg>
#include <queue>
#include <mutex>
#include <thread>
#include <atomic>
#include <condition_variable>

class RpcLogger
{
public:
    explicit RpcLogger(const char *argv0)
    {
        google::InitGoogleLogging(argv0);
        FLAGS_logtostderr = true;
        FLAGS_colorlogtostderr = true;
    }

    ~RpcLogger()
    {
        google::ShutdownGoogleLogging();
    }

    static void Info(const std::string &message)
    {
        async_.push(message);
    }

    static void Info(const char *fmt, ...)
    {
        char buf[1024];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        async_.push(buf);
    }

    static void Warning(const std::string &message)
    {
        LOG(WARNING) << message;
    }

    static void Warning(const char *fmt, ...)
    {
        char buf[1024];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        LOG(WARNING) << buf;
    }

    // Warn 是 Warning 的短别名
    static void Warn(const std::string &message) { Warning(message); }

    static void Warn(const char *fmt, ...)
    {
        char buf[1024];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        Warning(buf);
    }

    static void Error(const std::string &message)
    {
        LOG(ERROR) << message;
    }

    static void Error(const char *fmt, ...)
    {
        char buf[1024];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        LOG(ERROR) << buf;
    }

    static void Fatal(const std::string &message)
    {
        LOG(FATAL) << message;
    }

    static void Fatal(const char *fmt, ...)
    {
        char buf[1024];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        LOG(FATAL) << buf;
    }

private:
    RpcLogger(const RpcLogger &) = delete;
    RpcLogger &operator=(const RpcLogger &) = delete;

    class AsyncLogger
    {
    public:
        AsyncLogger() : stop_(false), worker_(&AsyncLogger::run, this) {};

        ~AsyncLogger()
        {
            stop_ = true;
            cv_.notify_one();
            worker_.join();
        }

        void push(const std::string &msg)
        {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                // 有界队列：超过上限直接丢弃，保护业务线程不被日志拖慢，防止 OOM
                if (queue_.size() >= kMaxQueueSize)
                    return;
                queue_.push(msg);
            }
            cv_.notify_one();
        }

    private:
        static constexpr size_t kMaxQueueSize = 100000; // 最多缓冲 10 万条，约 100MB
        std::queue<std::string> queue_;
        std::mutex mutex_;
        std::condition_variable cv_;
        std::atomic<bool> stop_;
        std::thread worker_;

        void run()
        {
            while (true)
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this]
                         { return !queue_.empty() || stop_.load(); });

                while (!queue_.empty())
                {
                    std::string msg = queue_.front();
                    queue_.pop();
                    lock.unlock();
                    LOG(INFO) << msg; // 写盘时不持锁，避免阻塞 push()
                    lock.lock();
                }

                if (stop_.load())
                    break;
            }
        }
    };
    static AsyncLogger async_;
};
