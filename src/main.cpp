#include <drogon/drogon.h>
#include <filesystem>
#include <string>

int main() {
  if (std::filesystem::exists("config.json")) {
    drogon::app().loadConfigFile("config.json");
  } else {
    drogon::app().loadConfigFile("../config.json");
  }
  drogon::app().addListener("0.0.0.0", 5566);
  drogon::app().run();
  return 0;
}
