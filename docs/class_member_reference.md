# CloudServer 类 / 成员 / 函数参考手册

本文档用于记录当前后端代码中所有公开类型（`class/struct/enum`）及其成员字段、成员函数作用。

文档范围：
1. `src/adapters/*.h`
2. `src/common/*.h`
3. `src/controllers/*.h`
4. `src/filters/*.h`
5. `src/repositories/*.h`
6. `src/services/*.h`

说明：
1. 文档以当前代码为准，后续新增类型请同步补充。
2. 函数签名在文档中使用简化写法，精确签名请以源码为准。

## 1. Adapters

### 1.1 `RgwKeyPair`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：表示一组 S3 访问密钥。

| 成员 | 类型 | 作用 |
|---|---|---|
| `accessKey` | `std::string` | AK（Access Key）明文 |
| `secretKey` | `std::string` | SK（Secret Key）明文 |

### 1.2 `RgwUserStats`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：表示 RGW 用户容量快照统计。

| 成员 | 类型 | 作用 |
|---|---|---|
| `totalBytes` | `int64_t` | 当前总容量（字节） |
| `totalObjects` | `int64_t` | 当前对象数 |

### 1.3 `RgwUsageSummary`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：表示 RGW usage 聚合结果。

| 成员 | 类型 | 作用 |
|---|---|---|
| `ops` | `int64_t` | 总请求数 |
| `successfulOps` | `int64_t` | 成功请求数 |
| `bytesIn` | `int64_t` | 入流量 |
| `bytesOut` | `int64_t` | 出流量 |

### 1.4 `RgwBucketInfo`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：表示桶基本信息。

| 成员 | 类型 | 作用 |
|---|---|---|
| `name` | `std::string` | 桶名 |
| `tenant` | `std::string` | 桶所属 tenant |

### 1.5 `RgwObjectInfo`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：表示对象基础元信息。

| 成员 | 类型 | 作用 |
|---|---|---|
| `key` | `std::string` | 对象键名 |
| `size` | `int64_t` | 对象大小（字节） |
| `mtime` | `std::string` | 修改时间字符串 |
| `etag` | `std::string` | ETag |

### 1.6 `RgwObjectListPage`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：表示对象分页列表结果。

| 成员 | 类型 | 作用 |
|---|---|---|
| `objects` | `std::vector<RgwObjectInfo>` | 当前页对象列表 |
| `truncated` | `bool` | 是否截断（是否还有下一页） |
| `nextMarker` | `std::string` | 下一页游标 |

### 1.7 `RgwCommandError`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：封装 RGW 命令错误。

| 成员 | 类型 | 作用 |
|---|---|---|
| `code` | `int` | 错误码（通常映射到 `ErrorCode`） |
| `message` | `std::string` | 错误说明 |
| `stderrText` | `std::string` | 命令标准错误输出 |

### 1.8 `CmdResult`（struct）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：封装命令执行结果。

| 成员 | 类型 | 作用 |
|---|---|---|
| `exitCode` | `int` | 进程退出码 |
| `stdoutText` | `std::string` | 标准输出文本 |
| `stderrText` | `std::string` | 标准错误文本 |

### 1.9 `RgwAdminAdapter`（class）
文件：[RgwAdminAdapter.h](/home/chen/projects/CloudServer/src/adapters/RgwAdminAdapter.h)

作用：统一封装 `radosgw-admin` 命令调用与结果解析。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `pool_` | `std::shared_ptr<trantor::ConcurrentTaskQueue>` | RGW 命令执行线程池 |
| `bin_` | `std::string` | RGW 管理命令路径，默认 `radosgw-admin` |

公开成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `RgwAdminAdapter(bin)` | 构造 | 初始化命令路径与线程池 |
| `healthCheckAsync(err)` | `Task<bool>` | 执行 RGW 管理命令探活 |
| `createUserWithGeneratedKeyAsync(tenant, uid, displayName, err)` | `Task<optional<RgwKeyPair>>` | 创建 tenant-user 并自动生成 AK/SK |
| `userExistsAsync(tenant, uid, err)` | `Task<bool>` | 判断 RGW 用户是否存在 |
| `createS3KeyAsync(tenant, uid, err)` | `Task<optional<RgwKeyPair>>` | 为现有 RGW 用户创建新 AK/SK |
| `removeS3KeyAsync(tenant, uid, accessKey, err)` | `Task<bool>` | 删除指定 AK（竞态补偿回收） |
| `getUserStatsAsync(rgwUserCompound, err)` | `Task<optional<RgwUserStats>>` | 查询用户容量统计 |
| `getUsageSummaryAsync(rgwUserCompound, startDate, endDate, err)` | `Task<optional<RgwUsageSummary>>` | 查询 usage 汇总 |
| `listBucketsAsync(rgwUserCompound, err)` | `Task<optional<vector<RgwBucketInfo>>>` | 列桶 |
| `listBucketObjectsAsync(bucket, rgwUserCompound, maxEntries, marker, err)` | `Task<optional<RgwObjectListPage>>` | 列对象（分页） |
| `getBucketPolicyAsync(bucket, rgwUserCompound, err)` | `Task<optional<string>>` | 读取桶策略 |
| `putBucketPolicyAsync(bucket, rgwUserCompound, policyJson, err)` | `Task<bool>` | 写入桶策略 |

私有成员函数（内部实现）：

| 函数 | 返回 | 作用 |
|---|---|---|
| `execBlocking(args)` | `CmdResult` | 同步执行 shell 命令 |
| `execAsync(args)` | `Task<CmdResult>` | 在线程池执行命令 |
| `parseJson(s)` | `optional<Json::Value>` | JSON 解析 |
| `parseKeyPair(json)` | `optional<RgwKeyPair>` | 提取密钥对 |
| `parseUserStats(json)` | `RgwUserStats` | 解析用户统计 |
| `parseUsageSummary(json)` | `RgwUsageSummary` | 解析 usage 汇总 |
| `parseBucketList(json)` | `vector<RgwBucketInfo>` | 解析桶列表 |
| `parseObjectList(json)` | `RgwObjectListPage` | 解析对象分页 |
| `shellQuote(s)` | `string` | 命令参数安全转义 |

## 2. Common

### 2.1 `ErrorCode`（enum class）
文件：[ErrorCode.h](/home/chen/projects/CloudServer/src/common/ErrorCode.h)

作用：统一业务错误码定义。

| 枚举值 | 数值 | 作用 |
|---|---|---|
| `kOk` | `0` | 成功 |
| `kBadRequest` | `10001` | 参数错误 |
| `kUnauthorized` | `10002` | 未授权 |
| `kUserNotFound` | `10003` | 用户不存在 |
| `kPasswordMismatch` | `10004` | 密码不匹配 |
| `kInvalidCredentials` | `10005` | 凭证无效 |
| `kUserDisabled` | `10006` | 用户禁用 |
| `kTokenMissing` | `10007` | 缺少 token |
| `kTokenInvalid` | `10008` | token 无效 |
| `kDbError` | `10010` | 数据库错误 |
| `kRgwCommandFailed` | `10021` | RGW 命令失败 |
| `kRgwParseFailed` | `10022` | RGW 结果解析失败 |
| `kCredentialNotFound` | `10023` | 凭证未开通 |
| `kBucketNotFound` | `10024` | 桶不存在 |
| `kBucketPolicyNotFound` | `10025` | 桶策略不存在 |
| `kInternalError` | `19999` | 内部错误 |

### 2.2 `ServiceError`（struct）
文件：[ErrorCode.h](/home/chen/projects/CloudServer/src/common/ErrorCode.h)

作用：服务层统一错误对象。

| 成员 | 类型 | 作用 |
|---|---|---|
| `code` | `ErrorCode` | 错误码 |
| `message` | `std::string` | 错误消息 |
| `status` | `drogon::HttpStatusCode` | 对应 HTTP 状态码 |

### 2.3 `ErrorCode.h` 中自由函数
文件：[ErrorCode.h](/home/chen/projects/CloudServer/src/common/ErrorCode.h)

| 函数 | 返回 | 作用 |
|---|---|---|
| `toErrorValue(code)` | `int` | 枚举转数值 |
| `errorCodeFromInt(code)` | `ErrorCode` | 数值转枚举 |
| `defaultErrorMessage(code)` | `const char *` | 默认错误文案 |
| `defaultHttpStatus(code)` | `HttpStatusCode` | 默认 HTTP 状态 |
| `makeServiceError(code, message)` | `ServiceError` | 快速构造服务错误 |

### 2.4 `ApiResponse.h` 中自由函数
文件：[ApiResponse.h](/home/chen/projects/CloudServer/src/common/ApiResponse.h)

作用：统一 HTTP JSON 响应格式。

| 函数 | 返回 | 作用 |
|---|---|---|
| `makeOk(data)` | `HttpResponsePtr` | 生成成功响应（`code=0`） |
| `makeErr(int code, string msg, status)` | `HttpResponsePtr` | 生成错误响应（手动码） |
| `makeErr(ErrorCode code, string msg)` | `HttpResponsePtr` | 生成错误响应（自动默认信息） |
| `makeErr(ServiceError error)` | `HttpResponsePtr` | 直接从服务错误生成响应 |

### 2.5 `AppConfig.h` 中自由函数
文件：[AppConfig.h](/home/chen/projects/CloudServer/src/common/AppConfig.h)

作用：读取运行配置（环境变量优先，其次 config）。

| 函数 | 返回 | 作用 |
|---|---|---|
| `getJwtSecret()` | `string` | JWT 密钥 |
| `getJwtExpiresIn()` | `int` | JWT 过期秒数 |
| `getBootstrapAdminUsername()` | `string` | 启动期管理员用户名 |
| `getBootstrapAdminPassword()` | `string` | 启动期管理员密码 |
| `getSecretCipherKeyB64()` | `string` | 获取 SK 加密密钥（Base64） |
| `isUsageAutoSyncEnabled()` | `bool` | 是否启用 usage 自动采集 |
| `getUsageAutoSyncIntervalSec()` | `int` | usage 自动采集周期（秒） |

### 2.6 `Base64Codec`（class）
文件：[CodecUtils.h](/home/chen/projects/CloudServer/src/common/CodecUtils.h)

作用：Base64 编解码工具类。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `encode(string plain)` | `string` | 字符串编码 |
| `encode(vector<uint8_t> data)` | `string` | 字节数组编码 |
| `encode(uint8_t *data, size)` | `string` | 指针数据编码 |
| `decodeToString(encoded)` | `string` | 解码为字符串 |
| `decodeToBytes(encoded)` | `vector<uint8_t>` | 解码为字节数组 |
| `IsValidBase64(str)` | `bool` | 判断是否是合法 Base64 |

### 2.7 `JwtClaims`（struct）
文件：[JwtHelper.h](/home/chen/projects/CloudServer/src/common/JwtHelper.h)

作用：JWT 载荷中的业务字段。

| 成员 | 类型 | 作用 |
|---|---|---|
| `userId` | `int64_t` | 平台用户 ID |
| `username` | `std::string` | 用户名 |

### 2.8 `JwtHelper.h` 中类型别名与自由函数
文件：[JwtHelper.h](/home/chen/projects/CloudServer/src/common/JwtHelper.h)

| 名称 | 类型 | 作用 |
|---|---|---|
| `json_trait` | `using` | jwt-cpp 的 json trait |
| `issueJwt(userId, username, secret, expiresSec)` | `string` | 签发 JWT |
| `verifyJwt(token, secret, outClaims)` | `bool` | 验证 JWT 并提取 claims |

### 2.9 `RgwTaskPool`（class）
文件：[RgwTaskPool.h](/home/chen/projects/CloudServer/src/common/RgwTaskPool.h)

作用：提供 RGW 命令执行线程池单例。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `instance()` | `shared_ptr<ConcurrentTaskQueue>` | 返回线程池单例 |

### 2.10 `QueueTaskAwaiter<T>`（template class）
文件：[TaskQueueAwaiter.h](/home/chen/projects/CloudServer/src/common/TaskQueueAwaiter.h)

作用：把阻塞任务包装为协程可等待对象，在线程池执行后回到事件循环恢复协程。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `queue_` | `shared_ptr<ConcurrentTaskQueue>` | 执行任务的线程池 |
| `task_` | `function<T()>` | 实际任务 |
| `resumeLoop_` | `trantor::EventLoop *` | 恢复协程的事件循环 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `QueueTaskAwaiter(queue, task, resumeLoop)` | 构造 | 初始化 awaiter |
| `await_suspend(handle)` | `void` | 提交任务并在完成后恢复协程 |

`TaskQueueAwaiter.h` 还提供自由函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `runOnTaskQueueCoro(queue, task, resumeLoop)` | `QueueTaskAwaiter<T>` | 构造 awaiter 的便捷入口 |

### 2.11 `TenantNaming.h` 中自由函数
文件：[TenantNaming.h](/home/chen/projects/CloudServer/src/common/TenantNaming.h)

作用：tenant-user 命名规则生成。

| 函数 | 返回 | 作用 |
|---|---|---|
| `toBase36(value)` | `string` | 10 进制转 36 进制 |
| `buildTenant(userId)` | `string` | 构造 tenant，格式 `u_<base36>` |
| `buildRgwCompoundUser(tenant, uid)` | `string` | 构造 `<tenant>$<uid>` |

## 3. Controllers

### 3.1 `AuthController`（class）
文件：[AuthController.h](/home/chen/projects/CloudServer/src/controllers/AuthController.h)

作用：认证接口入口。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `login(req, cb)` | `Task<>` | 用户登录并返回 JWT |

### 3.2 `CredentialController`（class）
文件：[CredentialController.h](/home/chen/projects/CloudServer/src/controllers/CredentialController.h)

作用：凭证管理接口入口。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `provision(req, cb)` | `Task<>` | 开通或复用 RGW 凭证 |
| `current(req, cb)` | `Task<>` | 查询当前脱敏凭证 |

### 3.3 `HealthController`（class）
文件：[HealthController.h](/home/chen/projects/CloudServer/src/controllers/HealthController.h)

作用：服务健康检查入口。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `status(req, cb)` | `Task<>` | 返回当前探活结果 |

### 3.4 `UsageController`（class）
文件：[UsageController.h](/home/chen/projects/CloudServer/src/controllers/UsageController.h)

作用：用量相关接口入口。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `overview(req, cb)` | `Task<>` | 读取 `usage_daily` 汇总 |
| `trend(req, cb)` | `Task<>` | 读取趋势曲线（day/week/month） |
| `sync(req, cb)` | `Task<>` | 主动同步某日 usage 到数据库 |

### 3.5 `BucketController`（class）
文件：[BucketController.h](/home/chen/projects/CloudServer/src/controllers/BucketController.h)

作用：桶和对象展示接口入口。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `listBuckets(req, cb)` | `Task<>` | 列桶 |
| `listObjects(req, cb)` | `Task<>` | 列对象（分页） |

### 3.6 `BucketPolicyController`（class）
文件：[BucketPolicyController.h](/home/chen/projects/CloudServer/src/controllers/BucketPolicyController.h)

作用：Bucket Policy 接口入口。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `getPolicy(req, cb)` | `Task<>` | 读取桶策略 |
| `putPolicy(req, cb)` | `Task<>` | 写入桶策略 |
| `templates(req, cb)` | `Task<>` | 获取内置策略模板 |
| `validate(req, cb)` | `Task<>` | 校验策略语义并返回问题列表 |

## 4. Filters

### 4.1 `JwtAuthFilter`（class）
文件：[JwtAuthFilter.h](/home/chen/projects/CloudServer/src/filters/JwtAuthFilter.h)

作用：JWT 鉴权过滤器，验证 token 后写入请求属性。

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `doFilter(req, fcb, fccb)` | `void` | 校验 `Authorization`，失败短路，成功继续链路 |

## 5. Repositories

### 5.1 `AuditLogRepository`（class）
文件：[AuditLogRepository.h](/home/chen/projects/CloudServer/src/repositories/AuditLogRepository.h)

作用：审计日志写入访问层。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `AuditLogRepository(db)` | 构造 | 注入数据库客户端 |
| `insert(userId, action, target, result, detail)` | `Task<void>` | 写一条审计日志 |

### 5.2 `CredentialRecord`（struct）
文件：[CredentialRepository.h](/home/chen/projects/CloudServer/src/repositories/CredentialRepository.h)

作用：映射 `rgw_credentials` 行对象。

| 成员 | 类型 | 作用 |
|---|---|---|
| `id` | `int64_t` | 主键 |
| `bindingId` | `int64_t` | 绑定 ID |
| `accessKey` | `std::string` | AK |
| `secretCiphertext` | `std::string` | SK 密文 |
| `isActive` | `bool` | 是否启用 |

### 5.3 `CredentialRepository`（class）
文件：[CredentialRepository.h](/home/chen/projects/CloudServer/src/repositories/CredentialRepository.h)

作用：凭证存取与状态变更。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `CredentialRepository(db)` | 构造 | 注入数据库客户端 |
| `findActiveByBindingId(bindingId)` | `Task<optional<CredentialRecord>>` | 查询当前有效凭证 |
| `insertActive(bindingId, accessKey, secretCiphertext)` | `Task<void>` | 插入新有效凭证 |
| `revokeAllByBindingId(bindingId)` | `Task<void>` | 撤销该绑定下所有有效凭证 |

### 5.4 `TenantBinding`（struct）
文件：[TenantBindingRepository.h](/home/chen/projects/CloudServer/src/repositories/TenantBindingRepository.h)

作用：映射 `rgw_tenant_bindings` 行对象。

| 成员 | 类型 | 作用 |
|---|---|---|
| `id` | `int64_t` | 主键 |
| `userId` | `int64_t` | 平台用户 ID |
| `tenant` | `std::string` | RGW tenant |
| `rgwUid` | `std::string` | RGW uid（默认 `owner`） |
| `rgwUserCompound` | `std::string` | `<tenant>$<uid>` |

### 5.5 `TenantBindingRepository`（class）
文件：[TenantBindingRepository.h](/home/chen/projects/CloudServer/src/repositories/TenantBindingRepository.h)

作用：tenant-user 绑定关系访问层。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `TenantBindingRepository(db)` | 构造 | 注入数据库客户端 |
| `findByUserId(userId)` | `Task<optional<TenantBinding>>` | 按用户查绑定 |
| `findByUserIdForUpdate(userId)` | `Task<optional<TenantBinding>>` | `FOR UPDATE` 查绑定 |
| `create(userId, tenant, rgwUid, rgwUserCompound)` | `Task<TenantBinding>` | 创建绑定 |

### 5.6 `UsageDailyRepository`（class）
文件：[UsageDailyRepository.h](/home/chen/projects/CloudServer/src/repositories/UsageDailyRepository.h)

作用：`usage_daily` 表写入层。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `UsageDailyRepository(db)` | 构造 | 注入数据库客户端 |
| `upsertDailyUsage(rgwUserCompound, statDate, bytesIn, bytesOut, ops, totalBytes)` | `Task<void>` | 当日 usage upsert |

### 5.7 `UserRecord`（struct）
文件：[UserRepository.h](/home/chen/projects/CloudServer/src/repositories/UserRepository.h)

作用：映射 `users` 行对象。

| 成员 | 类型 | 作用 |
|---|---|---|
| `id` | `int64_t` | 主键 |
| `username` | `std::string` | 用户名 |
| `passwordHash` | `std::string` | 密码哈希/明文兼容字段 |
| `role` | `std::string` | 角色 |
| `status` | `int` | 用户状态 |

### 5.8 `UserRepository`（class）
文件：[UserRepository.h](/home/chen/projects/CloudServer/src/repositories/UserRepository.h)

作用：用户读取访问层。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `UserRepository(db)` | 构造 | 注入数据库客户端 |
| `findByUsername(username)` | `Task<optional<UserRecord>>` | 按用户名查询 |

## 6. Services

### 6.1 `AuthenticatedUser`（struct）
文件：[AuthService.h](/home/chen/projects/CloudServer/src/services/AuthService.h)

作用：认证成功后的用户上下文。

| 成员 | 类型 | 作用 |
|---|---|---|
| `id` | `int64_t` | 用户 ID |
| `username` | `std::string` | 用户名 |
| `role` | `std::string` | 角色 |
| `bootstrap` | `bool` | 是否 bootstrap 管理员 |

### 6.2 `AuthLoginResult`（struct）
文件：[AuthService.h](/home/chen/projects/CloudServer/src/services/AuthService.h)

作用：登录结果包装。

| 成员 | 类型 | 作用 |
|---|---|---|
| `user` | `optional<AuthenticatedUser>` | 成功结果 |
| `error` | `optional<ServiceError>` | 失败错误 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `ok()` | `bool` | 是否登录成功 |

### 6.3 `AuthService`（class）
文件：[AuthService.h](/home/chen/projects/CloudServer/src/services/AuthService.h)

作用：登录业务编排与审计。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |

公开成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `AuthService(db)` | 构造 | 注入数据库客户端 |
| `login(username, password)` | `Task<AuthLoginResult>` | 登录流程（DB 用户 + bootstrap） |

私有成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `verifyPassword(inputPassword, storedPasswordHash)` | `bool` | 密码格式兼容校验 |
| `recordLoginAudit(userId, username, result, reason)` | `Task<void>` | 写登录审计 |

### 6.4 `ProvisionResult`（struct）
文件：[RgwProvisionService.h](/home/chen/projects/CloudServer/src/services/RgwProvisionService.h)

作用：凭证开通结果。

| 成员 | 类型 | 作用 |
|---|---|---|
| `tenant` | `std::string` | tenant 名 |
| `rgwUid` | `std::string` | RGW uid |
| `rgwUser` | `std::string` | 组合用户名 |
| `accessKey` | `std::string` | AK |
| `secretKey` | `std::string` | SK（首次返回） |
| `secretReturned` | `bool` | 是否返回了 SK 明文 |

### 6.5 `CurrentCredentialResult`（struct）
文件：[RgwProvisionService.h](/home/chen/projects/CloudServer/src/services/RgwProvisionService.h)

作用：当前凭证查询结果。

| 成员 | 类型 | 作用 |
|---|---|---|
| `tenant` | `std::string` | tenant |
| `rgwUid` | `std::string` | RGW uid |
| `rgwUser` | `std::string` | 组合用户名 |
| `accessKeyMasked` | `std::string` | 脱敏 AK |

### 6.6 `RgwProvisionService`（class）
文件：[RgwProvisionService.h](/home/chen/projects/CloudServer/src/services/RgwProvisionService.h)

作用：凭证开通与当前凭证查询。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |
| `rgw_` | `RgwAdminAdapter` | RGW 命令适配器 |

公开成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `RgwProvisionService(db, rgw)` | 构造 | 注入依赖 |
| `provisionForUser(userId, username, error)` | `Task<optional<ProvisionResult>>` | 开通/复用凭证（短事务+RGW+短事务） |
| `getCurrentCredentialForUser(userId, error)` | `Task<optional<CurrentCredentialResult>>` | 当前凭证查询 |

私有成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `encryptSecret(plain, error)` | `optional<string>` | SK 加密（AES-256-GCM） |
| `maskAccessKey(ak)` | `string` | AK 脱敏 |
| `buildRgwServiceError(error)` | `ServiceError` | RGW 错误映射 |
| `recordProvisionAudit(userId, target, result, detail)` | `Task<void>` | provision 审计日志 |

### 6.7 `UsageOverview`（struct）
文件：[UsageService.h](/home/chen/projects/CloudServer/src/services/UsageService.h)

作用：`usage/overview` 展示模型。

| 成员 | 类型 | 作用 |
|---|---|---|
| `rgwUser` | `std::string` | RGW 用户名 |
| `totalBytes` | `int64_t` | 总容量 |
| `ops` | `int64_t` | 请求数 |
| `bytesIn` | `int64_t` | 入流量 |
| `bytesOut` | `int64_t` | 出流量 |
| `lastStatDate` | `std::string` | 最近统计日期 |

### 6.8 `UsageOverviewResult`（struct）
文件：[UsageService.h](/home/chen/projects/CloudServer/src/services/UsageService.h)

作用：`usage/overview` 业务返回包装。

| 成员 | 类型 | 作用 |
|---|---|---|
| `data` | `optional<UsageOverview>` | 成功数据 |
| `error` | `optional<ServiceError>` | 错误信息 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `ok()` | `bool` | 是否成功 |

### 6.8.1 `UsageTrendPoint`（struct）
文件：[UsageService.h](/home/chen/projects/CloudServer/src/services/UsageService.h)

作用：`usage/trend` 单个周期数据点模型。

| 成员 | 类型 | 作用 |
|---|---|---|
| `statDate` | `std::string` | 周期起始日期（YYYY-MM-DD） |
| `totalBytes` | `int64_t` | 当日容量快照 |
| `ops` | `int64_t` | 当日请求数 |
| `bytesIn` | `int64_t` | 当日入流量 |
| `bytesOut` | `int64_t` | 当日出流量 |

### 6.8.2 `UsageTrend`（struct）
文件：[UsageService.h](/home/chen/projects/CloudServer/src/services/UsageService.h)

作用：`usage/trend` 业务返回数据模型。

| 成员 | 类型 | 作用 |
|---|---|---|
| `rgwUser` | `std::string` | RGW 用户名 |
| `days` | `int` | 查询窗口天数 |
| `granularity` | `std::string` | 聚合粒度（day/week/month） |
| `rangeStart` | `std::string` | 查询窗口起始日期 |
| `rangeEnd` | `std::string` | 查询窗口结束日期 |
| `points` | `std::vector<UsageTrendPoint>` | 按日趋势点列表 |

### 6.8.3 `UsageTrendResult`（struct）
文件：[UsageService.h](/home/chen/projects/CloudServer/src/services/UsageService.h)

作用：`usage/trend` 业务返回包装。

| 成员 | 类型 | 作用 |
|---|---|---|
| `data` | `optional<UsageTrend>` | 成功数据 |
| `error` | `optional<ServiceError>` | 错误信息 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `ok()` | `bool` | 是否成功 |

### 6.9 `UsageService`（class）
文件：[UsageService.h](/home/chen/projects/CloudServer/src/services/UsageService.h)

作用：读取 `usage_daily` 的概览和趋势数据。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `UsageService(db)` | 构造 | 注入数据库客户端 |
| `getOverviewForUser(userId)` | `Task<UsageOverviewResult>` | 聚合查询概览 |
| `getTrendForUser(userId, days, granularity)` | `Task<UsageTrendResult>` | 查询趋势（day/week/month），并补齐缺失周期 |

### 6.10 `UsageSyncResult`（struct）
文件：[UsageSyncService.h](/home/chen/projects/CloudServer/src/services/UsageSyncService.h)

作用：usage 同步结果模型。

| 成员 | 类型 | 作用 |
|---|---|---|
| `rgwUser` | `std::string` | RGW 用户 |
| `statDate` | `std::string` | 同步日期 |
| `totalBytes` | `int64_t` | 容量 |
| `ops` | `int64_t` | 请求数 |
| `bytesIn` | `int64_t` | 入流量 |
| `bytesOut` | `int64_t` | 出流量 |

### 6.10.1 `UsageBatchSyncResult`（struct）
文件：[UsageSyncService.h](/home/chen/projects/CloudServer/src/services/UsageSyncService.h)

作用：usage 自动采集批量执行结果。

| 成员 | 类型 | 作用 |
|---|---|---|
| `statDate` | `std::string` | 同步日期 |
| `totalUsers` | `int` | 参与同步的用户数 |
| `successUsers` | `int` | 同步成功用户数 |
| `failedUsers` | `int` | 同步失败用户数 |

### 6.11 `UsageSyncService`（class）
文件：[UsageSyncService.h](/home/chen/projects/CloudServer/src/services/UsageSyncService.h)

作用：调用 RGW 命令采集 usage 并写入 `usage_daily`。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |
| `rgw_` | `RgwAdminAdapter` | RGW 命令适配器 |

公开成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `UsageSyncService(db, rgw)` | 构造 | 注入依赖 |
| `syncDailyUsageForUser(userId, statDate, error)` | `Task<optional<UsageSyncResult>>` | 同步单日统计 |
| `syncDailyUsageForAllReadyUsers(statDate)` | `Task<UsageBatchSyncResult>` | 同步所有已开通用户（定时任务入口） |

私有成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `buildRgwServiceError(error)` | `ServiceError` | RGW 错误映射 |
| `recordSyncAudit(userId, target, result, detail)` | `Task<void>` | usage 同步审计 |

### 6.11.1 `UsageAutoSyncScheduler.h` 中自由函数
文件：[UsageAutoSyncScheduler.h](/home/chen/projects/CloudServer/src/services/UsageAutoSyncScheduler.h)

作用：注册后台 usage 自动采集任务。

| 函数 | 返回 | 作用 |
|---|---|---|
| `registerUsageAutoSyncScheduler()` | `void` | 注册定时采集任务（含单进程防重入） |

### 6.12 `HealthStatus`（struct）
文件：[HealthService.h](/home/chen/projects/CloudServer/src/services/HealthService.h)

作用：健康检查组件状态。

| 成员 | 类型 | 作用 |
|---|---|---|
| `dbReady` | `bool` | DB 是否可用 |
| `redisReady` | `bool` | Redis 是否可用 |
| `rgwReady` | `bool` | RGW 是否可用 |
| `rgwDataPlaneReady` | `bool` | RGW 数据面是否可读 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `allReady()` | `bool` | 判断 DB/Redis/RGW 控制面/数据面是否全部健康 |

### 6.13 `HealthCheckResult`（struct）
文件：[HealthService.h](/home/chen/projects/CloudServer/src/services/HealthService.h)

作用：健康检查结果包装。

| 成员 | 类型 | 作用 |
|---|---|---|
| `data` | `optional<HealthStatus>` | 成功状态 |
| `error` | `optional<ServiceError>` | 错误信息 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `ok()` | `bool` | 检查是否成功 |

### 6.14 `HealthService`（class）
文件：[HealthService.h](/home/chen/projects/CloudServer/src/services/HealthService.h)

作用：健康检查业务。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |
| `redis_` | `RedisClientPtr` | Redis 客户端 |
| `rgw_` | `RgwAdminAdapter` | RGW 命令适配器 |

成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `HealthService(db, redis, rgw)` | 构造 | 注入数据库/Redis/RGW 依赖 |
| `check()` | `Task<HealthCheckResult>` | 执行健康检查 |

### 6.15 `BucketSummary`（struct）
文件：[BucketService.h](/home/chen/projects/CloudServer/src/services/BucketService.h)

作用：桶展示模型。

| 成员 | 类型 | 作用 |
|---|---|---|
| `name` | `std::string` | 桶名 |
| `tenant` | `std::string` | tenant |

### 6.16 `ObjectSummary`（struct）
文件：[BucketService.h](/home/chen/projects/CloudServer/src/services/BucketService.h)

作用：对象展示模型。

| 成员 | 类型 | 作用 |
|---|---|---|
| `key` | `std::string` | 对象名 |
| `size` | `int64_t` | 对象大小 |
| `mtime` | `std::string` | 修改时间 |
| `etag` | `std::string` | 对象 ETag |

### 6.17 `BucketListResult`（struct）
文件：[BucketService.h](/home/chen/projects/CloudServer/src/services/BucketService.h)

作用：列桶结果包装。

| 成员 | 类型 | 作用 |
|---|---|---|
| `buckets` | `vector<BucketSummary>` | 桶列表 |

### 6.18 `ObjectListResult`（struct）
文件：[BucketService.h](/home/chen/projects/CloudServer/src/services/BucketService.h)

作用：列对象结果包装。

| 成员 | 类型 | 作用 |
|---|---|---|
| `bucket` | `std::string` | 桶名 |
| `objects` | `vector<ObjectSummary>` | 对象列表 |
| `truncated` | `bool` | 是否分页截断 |
| `nextMarker` | `std::string` | 下一页游标 |

### 6.19 `BucketService`（class）
文件：[BucketService.h](/home/chen/projects/CloudServer/src/services/BucketService.h)

作用：桶/对象展示业务编排。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |
| `rgw_` | `RgwAdminAdapter` | RGW 适配器 |

公开成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `BucketService(db, rgw)` | 构造 | 注入依赖 |
| `listBucketsForUser(userId, error)` | `Task<optional<BucketListResult>>` | 列桶 |
| `listObjectsForUser(userId, bucket, maxEntries, marker, error)` | `Task<optional<ObjectListResult>>` | 列对象 |

私有成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `buildRgwServiceError(error)` | `ServiceError` | RGW 错误映射 |
| `recordAudit(userId, action, target, result, detail)` | `Task<void>` | 桶/对象审计写入 |
| `loadReadyRgwUser(userId, error)` | `Task<optional<string>>` | 校验绑定与有效凭证并返回 RGW 用户 |

### 6.20 `BucketPolicyValidationIssue`（struct）
文件：[BucketPolicyService.h](/home/chen/projects/CloudServer/src/services/BucketPolicyService.h)

作用：单条策略校验问题。

| 成员 | 类型 | 作用 |
|---|---|---|
| `path` | `std::string` | 出问题的字段路径 |
| `message` | `std::string` | 校验提示文案 |

### 6.21 `BucketPolicyValidationResult`（struct）
文件：[BucketPolicyService.h](/home/chen/projects/CloudServer/src/services/BucketPolicyService.h)

作用：策略校验返回结果。

| 成员 | 类型 | 作用 |
|---|---|---|
| `valid` | `bool` | 是否通过校验 |
| `issues` | `std::vector<BucketPolicyValidationIssue>` | 问题列表 |
| `normalizedPolicy` | `Json::Value` | 归一化后的策略 JSON |

### 6.22 `BucketPolicyTemplate`（struct）
文件：[BucketPolicyService.h](/home/chen/projects/CloudServer/src/services/BucketPolicyService.h)

作用：内置策略模板模型。

| 成员 | 类型 | 作用 |
|---|---|---|
| `key` | `std::string` | 模板键 |
| `title` | `std::string` | 模板标题 |
| `description` | `std::string` | 模板描述 |
| `policy` | `Json::Value` | 模板策略正文 |

### 6.23 `BucketPolicyService`（class）
文件：[BucketPolicyService.h](/home/chen/projects/CloudServer/src/services/BucketPolicyService.h)

作用：Bucket Policy 读取/写入业务编排。

成员字段：

| 成员 | 类型 | 作用 |
|---|---|---|
| `db_` | `DbClientPtr` | 数据库客户端 |
| `rgw_` | `RgwAdminAdapter` | RGW 适配器 |

公开成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `BucketPolicyService(db, rgw)` | 构造 | 注入依赖 |
| `getPolicyForUser(userId, bucketName, error)` | `Task<optional<string>>` | 读取桶策略 |
| `putPolicyForUser(userId, bucketName, policyJson, error)` | `Task<bool>` | 写入桶策略 |
| `validatePolicyDocument(bucketName, policyJson)` | `BucketPolicyValidationResult` | 校验策略语义 |
| `buildPolicyTemplates(bucketName)` | `vector<BucketPolicyTemplate>` | 生成内置策略模板 |

私有成员函数：

| 函数 | 返回 | 作用 |
|---|---|---|
| `buildRgwServiceError(error)` | `ServiceError` | RGW 通用错误映射 |
| `buildBucketPolicyError(error)` | `ServiceError` | 识别桶不存在/策略不存在等语义错误 |
| `recordAudit(userId, action, target, result, detail)` | `Task<void>` | policy 审计写入 |
| `loadReadyRgwUser(userId, error)` | `Task<optional<string>>` | 校验绑定与有效凭证并返回 RGW 用户 |

## 7. 维护建议

1. 每新增一个 `.h` 类型，先在本文件添加条目，再提交代码。
2. 若成员字段语义变更，请同步更新“成员表”中的说明。
3. 若函数错误码语义变更，请同时更新：
   `docs/api.md` + `docs/backend_status.md` + 本文档。
