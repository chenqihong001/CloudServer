# CloudServer

基于 Ceph RGW 的对象存储后端，当前使用 `Drogon + MySQL + Redis` 实现控制台服务端能力。

## 当前进展

当前已经打通的能力：

1. Drogon 服务可编译、可启动。
2. `GET /api/v1/health` 已支持 `MySQL + Redis + RGW` 三组件探活。
3. JWT 登录接口可用。
4. RGW tenant-user 凭证开通主链路已接入，并完成短事务重构。
5. 当前凭证查询接口可用。
6. `usage/sync` 已可从 RGW 拉取单日统计并写入 `usage_daily`。
7. `buckets` / `objects` 展示接口已接通 RGW 命令链路。
8. `bucket-policy` 已支持读写、模板获取和策略语义校验。
9. `usage/overview` 已接入 `usage_daily` 聚合，并在无数据时返回零基线结构。
10. `usage/trend` 已支持近 N 天趋势读取，便于控制台图表渲染。
11. 登录、provision、usage sync、bucket/object/policy 已接入 `audit_logs` 审计日志。
12. 数据库结构已经对齐到 `tenant-user` 模型。

## 目录结构

核心目录如下：

1. `src/controllers`：HTTP 接口入口。
2. `src/services`：业务编排、短事务控制与错误语义。
3. `src/repositories`：MySQL 访问层。
4. `src/adapters`：RGW 外部命令适配层。
5. `src/common`：JWT、错误码、配置读取、线程池等通用能力。
6. `sql/mini.sql`：MVP 初始化表结构。

## 本地启动

1. 初始化数据库：

```sql
SOURCE /home/chen/projects/CloudServer/sql/mini.sql;
```

2. 编译项目：

```bash
cmake -S . -B build
cmake --build build
```

3. 启动服务：

```bash
./build/CloudOSS
```

默认监听端口是 `5566`。

## 登录说明

当前登录支持两种来源：

1. 数据库中的 `users` 表用户。
2. 开发阶段 bootstrap 管理员，配置在 [config.json](/home/chen/projects/CloudServer/config.json) 的 `custom_config.auth.bootstrap_admin`。

当前默认 bootstrap 管理员：

```json
{
  "username": "admin",
  "password": "admin123"
}
```

生产环境建议：

1. 创建真实数据库用户。
2. 修改 `jwt_secret`。
3. 关闭或替换 bootstrap 管理员默认口令。
4. 把密码格式从临时兼容模式迁移到正式哈希方案。

## `users.password_hash` 支持格式

为了兼容当前 MVP 阶段联调，后端支持以下密码存储格式：

1. `plain:admin123`
2. `{plain}admin123`
3. `md5:0192023a7bbd73250516f069df18b500`
4. `{md5}0192023a7bbd73250516f069df18b500`
5. 不带前缀时，后端会优先按 MD5 比较，再回退到明文比较

示例：

```sql
INSERT INTO users(username, password_hash, role, status)
VALUES ('admin', 'md5:0192023a7bbd73250516f069df18b500', 'admin', 1);
```

上面的 MD5 对应明文密码 `admin123`。

## 主要接口

1. `POST /api/v1/auth/login`
2. `GET /api/v1/health`
3. `POST /api/v1/credentials/provision`
4. `GET /api/v1/credentials/current`
5. `GET /api/v1/buckets`
6. `GET /api/v1/objects`
7. `GET /api/v1/bucket-policy`
8. `PUT /api/v1/bucket-policy`
9. `GET /api/v1/bucket-policy/templates`
10. `POST /api/v1/bucket-policy/validate`
11. `GET /api/v1/usage/overview`
12. `GET /api/v1/usage/trend`
13. `POST /api/v1/usage/sync`

详细接口说明见 [api.md](/home/chen/projects/CloudServer/docs/api.md)。
当前后端阶段状态见 [backend_status.md](/home/chen/projects/CloudServer/docs/backend_status.md)。
全量类/成员/函数说明见 [class_member_reference.md](/home/chen/projects/CloudServer/docs/class_member_reference.md)。

## 下一步建议

最值得继续推进的 3 个方向：

1. 把 `usage_daily` 的采集链路接上定时任务或日志入库流程。
2. 把 SK 的占位加密改成真正的 AES-GCM。
3. 给 `usage/trend` 补“缺失日期补零”与“按周/按月聚合”能力。
