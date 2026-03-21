# MVP第一阶段
1. 控制台用户登录后拿到 JWT
2. 在控制台点击“创建对象存储账号/密钥”后，后端调用 radosgw-admin 创建或获取 RGW 用户和 AK/SK
3. 后端把 AK/SK 返回给控制台（SK只返回一次），并持久化映射关系
4. 控制台用 AK/SK 调 S3（你的 QML C++ AWS SDK）完成桶列表和对象列表
5. 后端提供一个“基础用量接口”（用户总容量、请求数、出入流量），数据先来自 radosgw-admin usage show / user stats，暂不先做复杂日志管道

### 后端MVP模块
- Auth: 用户密码登录，签发JWT
- Credential: RGW用户映射 + AK/SK发放
- RgwAdminAdapter: 统一封装radosgw-admin命令执行
- Usage 已支持手动同步 + 自动定时同步，数据落 MySQL，后续可再演进到 Redis 热数据
- Auditlog: 关键操作审计（登录，发钥匙，删钥匙，策略变更）

### API
- GET /api/v1/health 健康检查
- POST /api/v1/auth/login 返回token
- POST /api/v1/credentials/provision 发放AK/SK（如果已存在则复用当前有效凭证）
- GET /api/v1/credentials/current 返回脱敏AK信息（不回明文SK）
- GET /api/v1/buckets 返回当前租户可见桶列表
- GET /api/v1/objects 返回指定桶对象列表（支持分页参数）
- GET /api/v1/bucket-policy 读取桶策略
- PUT /api/v1/bucket-policy 写入桶策略
- GET /api/v1/bucket-policy/templates 获取内置策略模板
- POST /api/v1/bucket-policy/validate 校验策略语义
- POST /api/v1/usage/sync 主动同步某一天的 RGW usage 到 `usage_daily`
- GET /api/v1/usage/overview 返回总容量/请求/流量汇总
- GET /api/v1/usage/trend 返回近 N 天用量趋势（day/week/month）

当前说明：

1. `usage/sync` 已经可以把 RGW 的单日 usage 与容量快照落到 `usage_daily`。
2. 目前的凭证接口已经按 tenant-user 模型工作，系统用户会映射到独立 RGW tenant。
3. `buckets` / `objects` 已提供后端展示能力，便于控制台快速完成桶与对象视图。
4. `bucket-policy` 已提供读写、模板和校验接口，支持控制台策略管理页面联调。
5. `usage/overview` 已经按 `usage_daily` 做聚合读取。
6. `usage/trend` 已支持 `day/week/month` 多粒度，并自动补齐缺失周期零值，便于控制台图表直连。
7. `health` 已支持 MySQL、Redis、RGW 控制面、RGW 数据面探活和 `ok/degraded` 状态输出。
8. `usage` 已接入后台定时采集，并增加单进程防重入保护。
9. `provision` 竞态下已接入 `key rm` 补偿回收。
10. `SK` 存储已改为 AES-256-GCM 密文。
