#pragma  once
#include <drogon/drogon.h>
#include <drogon/utils/coroutine.h>
namespace CloudOSS {
    
    class User {
        public:
        User() = default;
        ~User() = default;
        // 创建用户
       static drogon::Task<User> createUser();
        // 通过ID查找用户
        static drogon::Task<User> findUserById(int userId);
    };
}