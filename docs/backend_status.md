# Backend Status

## 当前已完成

截至目前，后端已经完成这些基础能力：

1. Drogon 服务可编译、可启动。
2. `GET /api/v1/health` 已可检查 MySQL、Redis、RGW（控制面）和 RGW 数据面状态。
3. JWT 登录接口已可用。
4. `users` 表登录与开发期 bootstrap 管理员双路径认证已实现。
5. 错误码和 HTTP 状态已集中管理，控制器层不再直接散落硬编码。
6. `credentials/provision` 已支持 tenant-user 模型。
7. `credentials/current` 已可返回当前 tenant-user 与脱敏 AK。
8. `buckets` / `objects` 展示接口已接通 RGW 读取链路。
9. `bucket-policy` 已支持读写、模板获取和策略语义校验。
10. `usage/sync` 已可调用 RGW 命令把单日统计写入 `usage_daily`。
11. `usage/overview` 已接入 `usage_daily` 聚合，并保持零基线兼容。
12. `usage/trend` 已支持 `day/week/month` 多粒度趋势查询并补齐缺失周期。
13. `usage` 自动采集定时任务已接入（启动后自动注册）。
14. `usage` 定时采集已加防重入（单进程内避免重叠执行）。
15. 登录、provision、usage sync、bucket/object/policy 已写入 `audit_logs`。
16. `SK` 持久化已切换为 AES-256-GCM 密文格式。
17. provision 竞态下已增加 RGW 多余 AK 自动回收（`key rm` 补偿）。

## 当前关键设计

### 1. tenant-user 模型

1. 一个系统用户对应一个 RGW tenant。
2. 当前固定 `rgw_uid = owner`。
3. 完整 RGW 用户标识为 `<tenant>$owner`。

### 2. provision 三段式流程

当前 `RgwProvisionService` 已拆成三段：

1. 短事务：查/建 tenant binding，并检查是否已有可复用 AK。
2. 事务外：执行 `radosgw-admin` 命令。
3. 短事务：再次确认凭证状态并落库。
4. 若步骤 3 发现并发请求已落库，会回收本请求在 RGW 侧新生成的多余 AK。

这样做的目的是避免把外部命令放在数据库长事务里。

### 3. 错误处理约定

1. 业务服务返回 `ServiceError`。
2. 控制器统一通过 `makeErr()` 生成响应。
3. RGW 错误区分为命令执行失败和返回解析失败。
4. Token 缺失与 Token 无效已拆成独立错误码，方便前端区分未登录和登录态失效。

### 4. usage MVP 链路

当前 `usage` 已拆成四步：

1. `POST /api/v1/usage/sync`：主动调用 RGW 命令拉取某一天的统计并落库。
2. `GET /api/v1/usage/overview`：从 `usage_daily` 汇总控制台首页数据。
3. `GET /api/v1/usage/trend`：读取趋势图表数据，支持 `day/week/month` 聚合并补齐缺失周期。
4. `UsageAutoSyncScheduler`：后台按配置周期自动执行全量同步。

这样做的目的是先让采集和读取都能独立验证，便于 MVP 阶段联调。

### 5. 桶与对象展示链路

当前新增两条接口：

1. `GET /api/v1/buckets`：列出当前 tenant-user 可见桶。
2. `GET /api/v1/objects`：按桶列对象，支持 `max_keys` 与 `marker`。

这两条接口沿用了统一鉴权、错误处理和审计写入规范。

### 6. Bucket Policy 链路

当前提供四条接口：

1. `GET /api/v1/bucket-policy`：读取指定桶的策略。
2. `PUT /api/v1/bucket-policy`：写入指定桶的策略。
3. `GET /api/v1/bucket-policy/templates`：读取内置策略模板。
4. `POST /api/v1/bucket-policy/validate`：校验策略语义并返回问题列表。

接口支持用 JSON 对象或 JSON 字符串提交策略文本，并复用统一错误码体系。

### 7. Health 链路

当前 `health` 返回以下组件状态：

1. `db`：MySQL 连通性。
2. `redis`：Redis `PING` 探活。
3. `rgw`：`radosgw-admin` 管理命令探活（控制面）。
4. `rgw_data_plane`：基于样本 tenant-user 的列桶探测（数据面）。

并输出总体 `status`（`ok` / `degraded`），方便控制台和运维观察。

## 当前已知限制

1. `SK` 加密默认值仍包含开发密钥兜底，生产环境必须改为环境变量注入并做好密钥轮换。
2. 自动采集防重入目前是“单进程内”保护，多实例部署仍建议加分布式锁或主从调度。
3. `health.rgw_data_plane` 当前采用“列桶”探测，尚未覆盖写入/删除等更深层数据面动作。
4. `objects` 接口当前依赖 `radosgw-admin bucket list` 输出格式，后续建议补样例回归测试。
5. `bucket-policy` 读写接口依赖 `radosgw-admin bucket policy` 命令参数形态，建议按现场 Ceph 版本验证并固化兼容层。
6. 当前策略语义校验是通用规则，后续可按业务场景增加更细粒度约束（如限制危险 Action）。
7. 自动采集目前仅同步当天，如需历史补数需要单独任务策略。

## 下一步建议

最推荐继续推进的顺序：

1. 自动采集任务增加分布式互斥（多实例下避免重复拉取）。
2. 增加完整回归测试（provision 竞态、trend 多粒度、health 数据面探测）。
3. 完成密钥轮换方案（双密钥窗口、历史密文迁移）。
4. 在现有 Bucket Policy 能力上继续补“模板版本管理 + 风险策略拦截”。
5. 按现场 Ceph 版本固化 RGW 命令兼容层。
