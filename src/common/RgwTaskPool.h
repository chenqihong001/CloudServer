#pragma once

#include <memory>
#include <trantor/utils/ConcurrentTaskQueue.h>

namespace cloud {

class RgwTaskPool {
public:
  static std::shared_ptr<trantor::ConcurrentTaskQueue> instance() {
    static auto pool =
        std::make_shared<trantor::ConcurrentTaskQueue>(4, "rgw-admin-pool");
    return pool;
  }
};

} // namespace cloud
