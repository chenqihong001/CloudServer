#include <drogon/drogon.h>
#include <exception>
#include <trantor/utils/Logger.h>
int main() {
  try {
    // Set HTTP listener address and port
    drogon::app().addListener("0.0.0.0", 5555);
    // Load config file
    // drogon::app().loadConfigFile("../config.json");
    drogon::app().loadConfigFile("D:/Projects/CloudServer/config.yaml");
    // Run HTTP framework,the method will block in the internal event loop
    drogon::app().run();
  } catch (std::exception &e) {
    LOG_ERROR << "Error:" << e.what();
  }
  return 0;
}
