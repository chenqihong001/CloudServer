#pragma once
#include <drogon/utils/coroutine.h>
#include <exception>
#include <functional>
#include <memory>
#include <type_traits>
#include <trantor/net/EventLoop.h>
#include <trantor/utils/ConcurrentTaskQueue.h>
namespace cloud {
template <typename T>
class QueueTaskAwaiter : public drogon::CallbackAwaiter<T> {
public:
  QueueTaskAwaiter(std::shared_ptr<trantor::ConcurrentTaskQueue> queue,
                   std::function<T()> task,
                   trantor::EventLoop *resumeLoop)
      : queue_(std::move(queue)),
        task_(std::move(task)),
        resumeLoop_(resumeLoop) {}

  void await_suspend(std::coroutine_handle<> handle) {
    // 把任务放到线程池中执行
    queue_->runTaskInQueue([this, handle]() mutable {
      // 连接任务和对应协程
      // 在线程池执行耗时任务
      try {
        if constexpr (std::is_void_v<T>) {
          task_();
        } else {
          this->setValue(task_());
        }
      } catch (...) {
        this->setException(std::current_exception());
      }
      // 在原线程恢复协程，协程是在哪个线程resume就会继续在哪个线程执行
      resumeLoop_->queueInLoop([handle]() mutable { handle.resume(); });
    });
  }

private:
  std::shared_ptr<trantor::ConcurrentTaskQueue> queue_; // 小线程池
  std::function<T()> task_;
  trantor::EventLoop *resumeLoop_;
};

template <typename T>
inline QueueTaskAwaiter<T> runOnTaskQueueCoro(
    const std::shared_ptr<trantor::ConcurrentTaskQueue> &queue,
    std::function<T()> task,
    trantor::EventLoop *resumeLoop =
        trantor::EventLoop::getEventLoopOfCurrentThread()) {
  return QueueTaskAwaiter<T>(queue, std::move(task), resumeLoop);
}

} // namespace cloud
