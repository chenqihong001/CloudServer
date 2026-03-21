# CloudServer API

## 统一响应

成功响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {}
}
```

失败响应：

```json
{
  "code": 10005,
  "message": "invalid username or password",
  "data": null
}
```

## 鉴权

### `GET /api/v1/health`

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "service": "cloudoss",
    "status": "degraded",
    "components": {
      "db": true,
      "redis": true,
      "rgw": true,
      "rgw_data_plane": true
    },
    "checked_at": "2026-03-21 12:34:56"
  }
}
```

说明：

1. `status` 为总体状态：`ok` 表示全部探活通过，`degraded` 表示至少一项不健康。
2. `components.db`、`components.redis`、`components.rgw` 为基础依赖探活结果。
3. `components.rgw_data_plane` 为 RGW 数据面读取探测（基于样本 tenant-user 列桶）。
4. 当系统尚无任何已开通 tenant-user 时，`rgw_data_plane` 会以“可用”返回，避免冷启动阶段误报。
5. 该接口用于运维/控制台观察，不要求所有组件都健康才返回成功响应。

### `POST /api/v1/auth/login`

请求：

```json
{
  "username": "admin",
  "password": "admin123"
}
```

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "token": "jwt_token",
    "expires_in": 7200,
    "user": {
      "id": 1,
      "username": "admin",
      "role": "admin",
      "bootstrap": true
    }
  }
}
```

说明：

1. `bootstrap=true` 表示当前登录使用的是开发期 bootstrap 管理员。
2. 当数据库中存在真实用户时，优先使用数据库用户。

## 凭证

### `POST /api/v1/credentials/provision`

请求头：

```txt
Authorization: Bearer <token>
```

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "tenant": "u_1",
    "rgw_uid": "owner",
    "rgw_user": "u_1$owner",
    "access_key": "AKIA...",
    "secret_key": "SECRET..."
  }
}
```

说明：

1. 首次 provision 会创建 tenant-user 并返回明文 `secret_key`。
2. 已存在有效凭证时，仅返回 `access_key`，`secret_key` 为空字符串。

### `GET /api/v1/credentials/current`

请求头：

```txt
Authorization: Bearer <token>
```

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "tenant": "u_1",
    "rgw_uid": "owner",
    "rgw_user": "u_1$owner",
    "access_key_masked": "ABCD****YZ"
  }
}
```

说明：

1. 当用户还没有开通 tenant-user 凭证时，接口返回 `10023`。

## 使用量

### `GET /api/v1/usage/overview`

请求头：

```txt
Authorization: Bearer <token>
```

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "rgw_user": "u_1$owner",
    "total_bytes": 0,
    "ops": 0,
    "bytes_in": 0,
    "bytes_out": 0,
    "last_stat_date": ""
  }
}
```

说明：

1. 该接口会按 `rgw_user_compound` 聚合 `usage_daily`。
2. 当用户已 provision 但暂时没有统计数据时，返回 0 值结构，方便前端直接展示。
3. 当用户尚未 provision 凭证时，接口返回 `10023`。

### `GET /api/v1/usage/trend`

请求头：

```txt
Authorization: Bearer <token>
```

请求参数：

1. `days`（可选）：默认 `7`，范围 `1-90`
2. `granularity`（可选）：`day` / `week` / `month`，默认 `day`

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "rgw_user": "u_1$owner",
    "days": 7,
    "granularity": "week",
    "range_start": "2026-03-15",
    "range_end": "2026-03-21",
    "points": [
      {
        "stat_date": "2026-03-16",
        "total_bytes": 0,
        "ops": 0,
        "bytes_in": 0,
        "bytes_out": 0
      }
    ],
    "count": 1
  }
}
```

说明：

1. 返回数据来源于 `usage_daily`，按时间窗口升序输出。
2. 当 `granularity=day` 时，接口会按查询窗口补齐缺失日期，缺失天的统计值为 `0`，`count=days`。
3. 当 `granularity=week/month` 时，接口会做周期聚合并补齐缺失周期，`stat_date` 表示周期起始日期。
4. 当用户尚未 provision 凭证时，接口返回 `10023`。
5. 当 `days` 不在 `1-90` 范围时，接口返回 `10001`。
6. 当 `granularity` 非 `day/week/month` 时，接口返回 `10001`。

### `POST /api/v1/usage/sync`

请求头：

```txt
Authorization: Bearer <token>
```

请求体：

```json
{
  "stat_date": "2026-03-21"
}
```

说明：

1. `stat_date` 可选，不传时默认同步当天。
2. 日期格式固定为 `YYYY-MM-DD`。
3. 接口会调用 `radosgw-admin user stats` 与 `radosgw-admin usage show`，并写入 `usage_daily`。
4. 系统还会按配置执行后台定时采集，无需每次都手动触发。

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "rgw_user": "u_1$owner",
    "stat_date": "2026-03-21",
    "total_bytes": 0,
    "ops": 0,
    "bytes_in": 0,
    "bytes_out": 0
  }
}
```

## 桶与对象

### `GET /api/v1/buckets`

请求头：

```txt
Authorization: Bearer <token>
```

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "buckets": [
      {
        "name": "demo-bucket",
        "tenant": "u_1"
      }
    ],
    "count": 1
  }
}
```

说明：

1. 接口会校验当前用户是否已具备有效 tenant-user 凭证。
2. 桶列表由 RGW 命令实时读取。

### `GET /api/v1/objects`

请求头：

```txt
Authorization: Bearer <token>
```

请求参数：

1. `bucket`（必填）：桶名
2. `max_keys`（可选）：默认 `100`，范围 `1-1000`
3. `marker`（可选）：分页游标

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "bucket": "demo-bucket",
    "truncated": false,
    "next_marker": "",
    "objects": [
      {
        "key": "a.txt",
        "size": 123,
        "mtime": "2026-03-21 10:00:00.000000Z",
        "etag": "etag-value"
      }
    ],
    "count": 1
  }
}
```

说明：

1. 接口会校验当前用户是否已具备有效 tenant-user 凭证。
2. 当 `max_keys` 不在 `1-1000` 范围内时返回 `10001`。

## Bucket Policy

### `GET /api/v1/bucket-policy`

请求头：

```txt
Authorization: Bearer <token>
```

请求参数：

1. `bucket`（必填）：桶名

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "bucket": "demo-bucket",
    "policy": {
      "Version": "2012-10-17",
      "Statement": []
    }
  }
}
```

说明：

1. 接口会校验当前用户是否已具备有效 tenant-user 凭证。
2. 当桶不存在时返回 `10024`。
3. 当桶策略不存在时返回 `10025`。

### `PUT /api/v1/bucket-policy`

请求头：

```txt
Authorization: Bearer <token>
```

请求体：

```json
{
  "bucket": "demo-bucket",
  "policy": {
    "Version": "2012-10-17",
    "Statement": []
  }
}
```

说明：

1. `policy` 支持对象类型，也支持 JSON 字符串。
2. `policy` 不是合法 JSON 对象时返回 `10001`。
3. 当桶不存在时返回 `10024`。

### `GET /api/v1/bucket-policy/templates`

请求头：

```txt
Authorization: Bearer <token>
```

请求参数：

1. `bucket`（必填）：桶名，用于填充模板中的 Resource ARN

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "bucket": "demo-bucket",
    "templates": [
      {
        "key": "public_read_objects",
        "title": "Public Read Objects",
        "description": "Allow anonymous read (GetObject) for all objects.",
        "policy": {
          "Version": "2012-10-17",
          "Statement": []
        }
      }
    ],
    "count": 1
  }
}
```

### `POST /api/v1/bucket-policy/validate`

请求头：

```txt
Authorization: Bearer <token>
```

请求体：

```json
{
  "bucket": "demo-bucket",
  "policy": {
    "Version": "2012-10-17",
    "Statement": []
  }
}
```

响应：

```json
{
  "code": 0,
  "message": "OK",
  "data": {
    "bucket": "demo-bucket",
    "valid": false,
    "normalized_policy": {},
    "issues": [
      {
        "path": "Statement",
        "message": "Statement should not be empty"
      }
    ],
    "issue_count": 1
  }
}
```

说明：

1. `policy` 支持对象类型，也支持 JSON 字符串。
2. 校验失败时接口依然返回 `code=0`，通过 `data.valid=false` 和 `issues` 给出详细问题列表。

## 当前错误码

1. `10001`：请求参数错误。
2. `10002`：未认证或 token 无效。
3. `10005`：用户名或密码错误。
4. `10006`：用户已禁用。
5. `10007`：缺少 Bearer Token。
6. `10008`：Token 无效或已过期。
7. `10010`：数据库错误。
8. `10021`：RGW 命令执行失败。
9. `10022`：RGW 返回解析失败。
10. `10023`：凭证尚未开通。
11. `10024`：存储桶不存在。
12. `10025`：存储桶策略不存在。
13. `19999`：内部错误。
