cmake_minimum_required(VERSION 3.10)

project(CloudOSS)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Drogon CONFIG REQUIRED)
find_package(jwt-cpp CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_path(CPPCODEC_INCLUDE_DIRS "cppcodec/base32_crockford.hpp")

set(SOURCES
    "src/main.cpp"
    "src/adapters/RgwAdminAdapter.cpp"
    "src/controllers/AuthController.cpp"
    "src/controllers/BucketController.cpp"
    "src/controllers/BucketPolicyController.cpp"
    "src/controllers/CredentialController.cpp"
    "src/controllers/HealthController.cpp"
    "src/controllers/UsageController.cpp"
    "src/filters/JwtAuthFilter.cpp"
    "src/repositories/AuditLogRepository.cpp"
    "src/repositories/CredentialRepository.cpp"
    "src/repositories/TenantBindingRepository.cpp"
    "src/repositories/UserRepository.cpp"
    "src/repositories/UsageDailyRepository.cpp"
    "src/services/AuthService.cpp"
    "src/services/BucketService.cpp"
    "src/services/BucketPolicyService.cpp"
    "src/services/HealthService.cpp"
    "src/services/RgwProvisionService.cpp"
    "src/services/UsageService.cpp"
    "src/services/UsageAutoSyncScheduler.cpp"
    "src/services/UsageSyncService.cpp"
)

add_executable(${PROJECT_NAME} ${SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE src)
target_link_libraries(${PROJECT_NAME} PRIVATE Drogon::Drogon)
target_link_libraries(${PROJECT_NAME} PRIVATE jwt-cpp::jwt-cpp)
target_link_libraries(${PROJECT_NAME} PRIVATE OpenSSL::Crypto)
target_include_directories(${PROJECT_NAME} PRIVATE ${CPPCODEC_INCLUDE_DIRS})
