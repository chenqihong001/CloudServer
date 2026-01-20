cmake_minimum_required(VERSION 3.10)

project(CloudOSS)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


find_package(Drogon CONFIG REQUIRED)


add_executable(${PROJECT_NAME} src/main.cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE  Drogon::Drogon)
