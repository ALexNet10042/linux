# 智能备份与版本管理文件系统 (SBVFS)

一个基于C语言核心和Python管理工具的智能文件系统，提供透明版本管理、自动备份、存储优化和数据完整性检查功能。

## 架构设计

### 混合架构：C语言核心 + Python管理工具

```
智能备份与版本管理文件系统架构
├── C语言核心层 (高性能)
│   ├── FUSE文件系统接口
│   ├── 版本管理引擎
│   ├── 智能存储优化引擎
│   ├── 数据完整性检查引擎
│   └── Unix Socket通信服务器
│
├── Python管理工具层 (易用性)
│   ├── 命令行管理工具 (sbvfs-admin)
│   ├── 配置管理系统
│   ├── 统计和监控工具
│   └── C-Python通信客户端
│
├── 通信层
│   ├── Unix Socket (默认)
│   ├── JSON-RPC协议
│   └── 二进制消息格式
│
└── 存储层
    ├── 原始文件存储
    ├── 版本备份存储 (去重压缩)
    └── 元数据存储 (B+树索引)
```

### 核心特性

1. **透明版本管理**
   - 自动创建文件版本（基于时间、大小变化、智能策略）
   - 版本去重和压缩存储
   - 一键版本恢复和历史浏览

2. **智能存储优化**
   - 数据块级去重 (4KB块大小)
   - 透明压缩 (ZLIB/LZMA/GZIP可选)
   - 自动清理未使用数据块
   - 智能缓存管理

3. **数据完整性保护**
   - SHA256文件校验和
   - 定期完整性检查
   - 损坏检测和自动修复
   - 事务日志保证一致性

4. **高性能设计**
   - C语言核心，极致性能
   - 多线程并发处理
   - 内存映射文件加速
   - 零拷贝数据传输

## 快速开始

### 系统要求
- Linux内核 4.4+ (支持FUSE)
- libfuse3 开发库
- Python 3.8+
- GCC编译器

### 安装步骤

```bash
# 1. 克隆项目
git clone <repository-url>
cd smart-backup-fs

# 2. 安装系统依赖
sudo apt-get install fuse3 libfuse3-dev python3-dev python3-pip

# 3. 编译C语言核心
make

# 4. 安装Python工具
pip install -r requirements.txt
```

### 配置文件

创建配置文件 `config.yaml`:

```yaml
storage:
  root_dir: "/data/sbvfs_root"
  backup_dir: "/data/sbvfs_backup"
  block_store_dir: "/data/sbvfs_blocks"

version:
  default_policy: "time_based"
  default_max_versions: 20
  time_interval: 1800

optimization:
  enable_compression: true
  compression_algorithm: "zlib"
  enable_deduplication: true

system:
  log_level: "INFO"
  daemonize: true
```

### 启动文件系统

```bash
# 挂载文件系统
./sbvfs /mnt/backup_fs -c config.yaml

# 在另一个终端，使用管理工具
sbvfs-admin status
sbvfs-admin stats
```

## 使用示例

### 基本文件操作

```bash
# 挂载文件系统
./sbvfs /mnt/sbvfs -c config.yaml -f

# 在挂载点创建文件
echo "Hello World" > /mnt/sbvfs/test.txt
cat /mnt/sbvfs/test.txt
ls -la /mnt/sbvfs/
```

### 版本管理

```bash
# 查看文件版本历史
sbvfs-admin versions /mnt/sbvfs/important.doc

# 创建新版本
sbvfs-admin versions /mnt/sbvfs/important.doc --action create

# 恢复到特定版本
sbvfs-admin restore /mnt/sbvfs/important.doc --version-id 1234567890

# 删除旧版本
sbvfs-admin versions /mnt/sbvfs/oldfile.txt --action delete --version-id 12345
```

### 系统管理

```bash
# 查看系统状态
sbvfs-admin status

# 查看存储统计
sbvfs-admin stats

# 验证文件完整性
sbvfs-admin verify /mnt/sbvfs/critical.data
sbvfs-admin verify  # 验证所有文件

# 清理未使用的数据块
sbvfs-admin cleanup
sbvfs-admin cleanup --dry-run  # 模拟运行

# 管理配置
sbvfs-admin config --action show
sbvfs-admin config --action validate
sbvfs-admin config --action save --output myconfig.yaml
```

## 高级功能

### 备份策略配置

支持四种备份策略：

1. **时间间隔策略** - 每隔N秒自动备份
2. **大小变化策略** - 文件大小变化超过阈值时备份
3. **手动策略** - 仅手动触发备份
4. **智能策略** - 根据文件类型、访问模式自动调整

```yaml
version:
  default_policy: "auto"           # 智能策略
  time_interval: 3600              # 1小时
  min_size_change: 1048576         # 1MB
  max_versions: 100                # 最多保留100个版本
```

### 存储优化配置

```yaml
optimization:
  enable_compression: true
  compression_algorithm: "lzma"    # 最高压缩率
  enable_deduplication: true
  block_size: 8192                 # 8KB块大小
  max_cache_size: 1073741824       # 1GB内存缓存
```

### 完整性检查配置

```yaml
integrity:
  enable_checksum: true
  algorithm: "sha256"
  check_interval: 86400            # 每天检查一次
  auto_repair: true                # 自动修复损坏文件
  backup_before_repair: true       # 修复前备份
```

## 开发指南

### 项目结构

```
.
├── c_src/                 # C语言核心源代码
│   ├── main.c            # 主程序入口
│   ├── sbvfs.c           # 核心文件系统实现
│   └── server.c          # 通信服务器
│
├── include/              # C语言头文件
│   ├── sbvfs.h          # 核心数据结构
│   └── server.h         # 服务器接口
│
├── python_tools/         # Python管理工具
│   ├── sbvfs_admin.py   # 主管理工具
│   ├── client.py        # 通信客户端
│   └── config.py        # 配置管理
│
├── tests/               # 测试代码
├── examples/            # 使用示例
├── docs/               # 文档
└── Makefile            # 构建系统
```

### 编译选项

```bash
# 调试版本
make debug

# 性能分析版本
make profile

# 静态代码分析
make analyze

# 代码格式化
make format

# 运行测试
make test
```

### 扩展开发

#### 添加新的管理命令

1. 在 `include/server.h` 中添加新的消息类型
2. 在 `c_src/server.c` 中实现消息处理函数
3. 在 `python_tools/client.py` 中添加客户端API
4. 在 `python_tools/sbvfs_admin.py` 中添加命令处理

#### 添加新的存储后端

实现自定义存储引擎接口：

```c
typedef struct {
    int (*store_block)(const void *data, size_t size, char *hash);
    int (*retrieve_block)(const char *hash, void *data, size_t *size);
    int (*delete_block)(const char *hash);
} storage_backend_t;
```

## 性能调优

### 内存配置

```yaml
system:
  max_cache_size: 2147483648      # 2GB缓存
  block_cache_size: 536870912      # 512MB块缓存
  metadata_cache_size: 134217728   # 128MB元数据缓存
```

### I/O优化

```yaml
storage:
  block_size: 16384               # 16KB块大小（适合SSD）
  read_ahead: 524288              # 512KB预读
  write_buffer: 1048576           # 1MB写缓冲
  direct_io: false                # 启用直接I/O（绕过缓存）
```

### 并发配置

```yaml
concurrency:
  worker_threads: 4               # 工作线程数
  io_threads: 2                   # I/O线程数
  max_connections: 100            # 最大客户端连接数
  lock_timeout: 5000              # 锁超时（毫秒）
```

## 故障排除

### 常见问题

1. **挂载失败**
   ```bash
   # 检查FUSE模块
   lsmod | grep fuse

   # 检查权限
   sudo ls -la /dev/fuse

   # 检查挂载点
   ls -la /mnt/sbvfs
   ```

2. **性能问题**
   ```bash
   # 监控I/O性能
   iostat -x 1

   # 监控内存使用
   free -h

   # 调整缓存大小
   ```

3. **通信失败**
   ```bash
   # 检查socket文件
   ls -la /tmp/sbvfs.sock

   # 测试连接
   sbvfs-admin status

   # 查看日志
   tail -f /var/log/sbvfs.log
   ```

### 调试模式

```bash
# 启用调试日志
./sbvfs /mnt/sbvfs -c config.yaml -d -f

# 查看详细日志
tail -f /var/log/syslog | grep sbvfs

# 使用strace跟踪系统调用
strace -f -o sbvfs.strace ./sbvfs /mnt/sbvfs
```

## 安全性考虑

### 访问控制
- 基于用户/组的权限管理
- ACL支持（扩展属性）
- 文件加密存储（可选）
- 审计日志记录

### 数据保护
- 加密通信（TLS支持）
- 安全的密钥管理
- 防篡改校验和
- 安全的删除机制

### 监控和审计
- 操作日志记录
- 性能指标收集
- 异常检测和告警
- 合规性报告

## 许可证

本项目采用 MIT 许可证。详见 LICENSE 文件。

## 贡献指南

1. Fork项目仓库
2. 创建功能分支 (`git checkout -b feature/AmazingFeature`)
3. 提交更改 (`git commit -m 'Add some AmazingFeature'`)
4. 推送到分支 (`git push origin feature/AmazingFeature`)
5. 创建Pull Request

## 支持

- 问题报告: GitHub Issues
- 文档: 项目Wiki
- 讨论: GitHub Discussions
- 邮件列表: sbvfs-dev@example.com

## 相关项目

- [ZFS](https://openzfs.org/) - 高级文件系统
- [Btrfs](https://btrfs.wiki.kernel.org/) - 写时复制文件系统
- [BorgBackup](https://www.borgbackup.org/) - 去重备份工具
- [git-annex](https://git-annex.branchable.com/) - 文件版本管理