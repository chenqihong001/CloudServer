### 数据库表
```sql
CREATE TABLE users (
  id BIGINT PRIMARY KEY AUTO_INCREMENT,
  username VARCHAR(64) NOT NULL UNIQUE,
  password_hash VARCHAR(255) NOT NULL,
  role VARCHAR(32) NOT NULL DEFAULT 'user', 用户角色
  status TINYINT NOT NULL DEFAULT 1, 用户状态
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP, 
  updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP
);

CREATE TABLE rgw_tenant_bindings (  用户与RGW租户绑定表，将系统用户映射到RGW的具体租户和用户，实现多租户隔离
  id BIGINT PRIMARY KEY AUTO_INCREMENT, 
  user_id BIGINT NOT NULL UNIQUE, 用户id
  tenant VARCHAR(64) NOT NULL UNIQUE, RGW租户名
  rgw_uid VARCHAR(64) NOT NULL DEFAULT 'owner', RGW uid
  rgw_user_compound VARCHAR(129) NOT NULL UNIQUE COMMENT '<tenant>$<uid>',  
  status TINYINT NOT NULL DEFAULT 1, 
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  updated_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  INDEX idx_tenant_uid (tenant, rgw_uid)
);

CREATE TABLE rgw_credentials ( RGW访问密钥表
  id BIGINT PRIMARY KEY AUTO_INCREMENT, 
  binding_id BIGINT NOT NULL, 关联 rgw_tenant_bindings.id 标识密钥属于哪个用户-租户绑定
  access_key VARCHAR(128) NOT NULL UNIQUE, 公开
  secret_key_ciphertext TEXT NOT NULL, 加密后的Secret Key，此处存储的是密文而非明文
  is_active TINYINT NOT NULL DEFAULT 1,  密钥是否有效
  created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,  
  revoked_at DATETIME NULL, 密钥被撤销时间，用于记录操作历史
  INDEX idx_binding_active (binding_id, is_active) 索引可以快速查找某个用户所有有效的密钥
);

CREATE TABLE usage_daily (  每日用量统计表
  id BIGINT PRIMARY KEY AUTO_INCREMENT, 
  rgw_user_compound VARCHAR(129) NOT NULL,  外键，关联rgw_tenant_bindings.rgw_user_compound标识统计对象
  stat_date DATE NOT NULL,  统计日期
  bytes_in BIGINT NOT NULL DEFAULT 0,    流入字节数
  bytes_out BIGINT NOT NULL DEFAULT 0, 流出字节数
  ops BIGINT NOT NULL DEFAULT 0, 操作次数
  total_bytes BIGINT NOT NULL DEFAULT 0,  总字节数
  UNIQUE KEY uk_user_date (rgw_user_compound, stat_date)
);


```