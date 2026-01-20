
#include <drogon/HttpAppFramework.h>
#include <drogon/RequestStream.h>
#include <drogon/drogon.h>
#include <drogon/orm/DbConfig.h>
#include <drogon/utils/FunctionTraits.h>
#include <exception>
#include <functional>
#include <iostream>
#include <trantor/utils/Logger.h>
using namespace drogon;
using Callback = std::function<void(const HttpResponsePtr &)>;
int main() {
  try {
    drogon::app().addListener("0.0.0.0", 5566);
    drogon::orm::MysqlConfig config;
    config.name = "default";
    config.databaseName = "cloud_oss";
    config.password = "0322";
    config.username = "xigua";
    config.host = "127.0.0.1";
    config.port = 3306;
    config.isFast = false;
    config.connectionNumber = 1;
    config.timeout = -1;
    drogon::app().addDbClient(config);
    drogon::app().registerHandler(
        "/test",
        [](const HttpRequestPtr &req, Callback &&callback) {
          LOG_INFO << "获取客户端请求test";
          auto dbClient = drogon::app().getDbClient();
          auto result = dbClient->execSqlSync("select * from users;");
        for( auto && row : result){
          std::string name = row["name"].as<std::string>();
          int id = row["id"].as<int>();
          LOG_INFO << "name:"<< name << " " << "id:" << id;
        }
        },
        {Get});
    drogon::app().run();

  } catch (std::exception &e) {
    LOG_ERROR << "Error:" << e.what();
  }
}

// int main() {
//   try {
//   } catch (std::exception &e) {
//     LOG_ERROR << "Error:" << e.what();
//   }
// }