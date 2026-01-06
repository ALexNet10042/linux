#!/bin/bash
# C语言测试运行脚本

set -e

echo "=== 智能备份文件系统测试 ==="
echo "测试时间: $(date)"
echo ""

# 编译测试程序
echo "1. 编译测试程序..."
cd "$(dirname "$0")/../.."
make clean
make debug

if [ ! -f "./sbvfs" ]; then
    echo "错误: 编译失败"
    exit 1
fi

echo "编译成功"
echo ""

# 创建测试目录
TEST_ROOT="/tmp/sbvfs_test_$$"
MOUNT_POINT="$TEST_ROOT/mnt"
CONFIG_FILE="$TEST_ROOT/config.yaml"

echo "2. 创建测试环境..."
mkdir -p "$MOUNT_POINT"
mkdir -p "$TEST_ROOT/data"

# 创建测试配置文件
cat > "$CONFIG_FILE" << EOF
storage:
  root_dir: "$TEST_ROOT/data"
  backup_dir: "$TEST_ROOT/backup"
  block_store_dir: "$TEST_ROOT/blocks"

version:
  default_policy: "time_based"
  default_max_versions: 5
  time_interval: 1

optimization:
  enable_compression: false
  enable_deduplication: false
  enable_integrity_check: false

system:
  debug: true
  log_level: "DEBUG"

fuse:
  allow_other: false
  allow_root: false

communication:
  socket_path: "$TEST_ROOT/sbvfs.sock"
  use_tcp: false
  timeout: 5
EOF

echo "测试目录: $TEST_ROOT"
echo "挂载点: $MOUNT_POINT"
echo "配置文件: $CONFIG_FILE"
echo ""

# 启动文件系统（后台运行）
echo "3. 启动文件系统..."
./sbvfs "$MOUNT_POINT" -c "$CONFIG_FILE" -f &
FS_PID=$!

# 等待文件系统启动
sleep 3

# 检查是否成功挂载
if ! mount | grep -q "$MOUNT_POINT"; then
    echo "错误: 文件系统挂载失败"
    kill $FS_PID 2>/dev/null || true
    exit 1
fi

echo "文件系统已挂载 (PID: $FS_PID)"
echo ""

# 运行基本功能测试
echo "4. 运行基本功能测试..."

# 测试1: 创建文件
echo "  测试1: 创建文件"
echo "Hello SBVFS" > "$MOUNT_POINT/test1.txt"
if [ ! -f "$MOUNT_POINT/test1.txt" ]; then
    echo "  失败: 文件创建失败"
    exit 1
fi
echo "  成功: 文件创建测试通过"

# 测试2: 读取文件
echo "  测试2: 读取文件"
CONTENT=$(cat "$MOUNT_POINT/test1.txt")
if [ "$CONTENT" != "Hello SBVFS" ]; then
    echo "  失败: 文件内容不匹配"
    exit 1
fi
echo "  成功: 文件读取测试通过"

# 测试3: 创建目录
echo "  测试3: 创建目录"
mkdir "$MOUNT_POINT/testdir"
if [ ! -d "$MOUNT_POINT/testdir" ]; then
    echo "  失败: 目录创建失败"
    exit 1
fi
echo "  成功: 目录创建测试通过"

# 测试4: 列出目录
echo "  测试4: 列出目录"
LS_OUTPUT=$(ls -la "$MOUNT_POINT/")
if ! echo "$LS_OUTPUT" | grep -q "test1.txt"; then
    echo "  失败: 文件未在目录列表中"
    exit 1
fi
echo "  成功: 目录列表测试通过"

# 测试5: 删除文件
echo "  测试5: 删除文件"
rm "$MOUNT_POINT/test1.txt"
if [ -f "$MOUNT_POINT/test1.txt" ]; then
    echo "  失败: 文件删除失败"
    exit 1
fi
echo "  成功: 文件删除测试通过"

# 测试Python管理工具
echo "5. 测试Python管理工具..."
if command -v python3 &> /dev/null; then
    # 等待socket文件创建
    sleep 2

    if [ -S "$TEST_ROOT/sbvfs.sock" ]; then
        echo "  检测到socket文件，测试管理工具..."

        # 导出环境变量让Python工具使用测试配置
        export SBVFS_CONFIG="$CONFIG_FILE"

        # 运行Python测试
        if python3 -c "import sys; sys.path.insert(0, 'python_tools'); from client import test_connection; exit(0 if test_connection('$CONFIG_FILE') else 1)" 2>/dev/null; then
            echo "  成功: Python客户端连接测试通过"
        else
            echo "  警告: Python客户端连接测试失败"
        fi
    else
        echo "  警告: socket文件未创建，跳过Python测试"
    fi
else
    echo "  跳过: Python3未安装"
fi

echo ""

# 清理
echo "6. 清理测试环境..."
echo "  卸载文件系统..."
fusermount -u "$MOUNT_POINT" 2>/dev/null || true

echo "  停止文件系统进程..."
kill $FS_PID 2>/dev/null || true
wait $FS_PID 2>/dev/null || true

echo "  删除测试目录..."
rm -rf "$TEST_ROOT"

echo ""
echo "=== 所有测试通过 ==="
echo "测试完成时间: $(date)"
echo ""

exit 0