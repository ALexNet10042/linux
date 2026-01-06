#!/usr/bin/env python3
"""
智能备份与版本管理文件系统 - Python管理工具配置模块
"""

import os
import json
import yaml
from pathlib import Path
from dataclasses import dataclass, field, asdict
from typing import Dict, List, Optional, Any
from enum import Enum


class CompressionAlgorithm(Enum):
    """压缩算法枚举"""
    NONE = "none"
    ZLIB = "zlib"
    LZMA = "lzma"
    GZIP = "gzip"


class BackupPolicy(Enum):
    """备份策略枚举"""
    TIME_BASED = "time_based"      # 基于时间间隔
    SIZE_BASED = "size_based"      # 基于大小变化
    MANUAL = "manual"              # 手动触发
    AUTO = "auto"                  # 自动智能策略


@dataclass
class StorageConfig:
    """存储配置"""
    root_dir: str = "/tmp/sbvfs_root"           # 根目录
    backup_dir: str = "/tmp/sbvfs_backup"       # 备份目录
    block_store_dir: str = "/tmp/sbvfs_blocks"  # 数据块存储目录

    block_size: int = 4096                      # 数据块大小（字节）
    max_cache_size: int = 100 * 1024 * 1024     # 最大缓存大小（字节）


@dataclass
class VersionConfig:
    """版本管理配置"""
    default_policy: BackupPolicy = BackupPolicy.TIME_BASED  # 默认备份策略
    default_max_versions: int = 20              # 默认最大版本数
    time_interval: int = 1800                   # 时间间隔（秒）
    min_size_change: int = 1024                 # 最小大小变化（字节）


@dataclass
class OptimizationConfig:
    """存储优化配置"""
    enable_compression: bool = True             # 启用压缩
    compression_algorithm: CompressionAlgorithm = CompressionAlgorithm.ZLIB
    enable_deduplication: bool = True           # 启用去重
    enable_integrity_check: bool = True         # 启用完整性检查
    check_interval: int = 3600                  # 检查间隔（秒）


@dataclass
class SystemConfig:
    """系统配置"""
    debug: bool = False                         # 调试模式
    log_level: str = "INFO"                     # 日志级别
    log_file: Optional[str] = None              # 日志文件路径
    daemonize: bool = False                     # 是否后台运行


@dataclass
class FuseConfig:
    """FUSE配置"""
    allow_other: bool = False                   # 允许其他用户访问
    allow_root: bool = False                    # 允许root用户访问
    default_permissions: bool = True            # 使用默认权限检查
    auto_unmount: bool = True                   # 自动卸载
    nonempty: bool = True                       # 允许非空挂载点


@dataclass
class CommunicationConfig:
    """通信配置"""
    socket_path: str = "/tmp/sbvfs.sock"        # Unix socket路径
    rpc_port: int = 9090                        # RPC端口（如果启用TCP）
    use_tcp: bool = False                       # 使用TCP socket
    timeout: int = 30                           # 超时时间（秒）


@dataclass
class SBVFSConfig:
    """完整的文件系统配置"""
    storage: StorageConfig = field(default_factory=StorageConfig)
    version: VersionConfig = field(default_factory=VersionConfig)
    optimization: OptimizationConfig = field(default_factory=OptimizationConfig)
    system: SystemConfig = field(default_factory=SystemConfig)
    fuse: FuseConfig = field(default_factory=FuseConfig)
    communication: CommunicationConfig = field(default_factory=CommunicationConfig)

    @classmethod
    def load_from_file(cls, config_path: str) -> 'SBVFSConfig':
        """从文件加载配置"""
        path = Path(config_path)
        if not path.exists():
            raise FileNotFoundError(f"配置文件不存在: {config_path}")

        with open(path, 'r') as f:
            if path.suffix.lower() in ['.yaml', '.yml']:
                data = yaml.safe_load(f)
            elif path.suffix.lower() == '.json':
                data = json.load(f)
            else:
                # 尝试自动检测
                try:
                    data = yaml.safe_load(f)
                except:
                    f.seek(0)
                    data = json.load(f)

        return cls.from_dict(data)

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> 'SBVFSConfig':
        """从字典创建配置"""
        # 处理嵌套配置
        storage_data = data.get('storage', {})
        version_data = data.get('version', {})
        optimization_data = data.get('optimization', {})
        system_data = data.get('system', {})
        fuse_data = data.get('fuse', {})
        communication_data = data.get('communication', {})

        # 转换枚举值
        if 'default_policy' in version_data:
            version_data['default_policy'] = BackupPolicy(version_data['default_policy'])

        if 'compression_algorithm' in optimization_data:
            optimization_data['compression_algorithm'] = CompressionAlgorithm(
                optimization_data['compression_algorithm']
            )

        return cls(
            storage=StorageConfig(**storage_data),
            version=VersionConfig(**version_data),
            optimization=OptimizationConfig(**optimization_data),
            system=SystemConfig(**system_data),
            fuse=FuseConfig(**fuse_data),
            communication=CommunicationConfig(**communication_data)
        )

    def to_dict(self) -> Dict[str, Any]:
        """转换为字典"""
        data = asdict(self)

        # 转换枚举值为字符串
        data['version']['default_policy'] = data['version']['default_policy'].value
        data['optimization']['compression_algorithm'] = \
            data['optimization']['compression_algorithm'].value

        return data

    def save_to_file(self, config_path: str, format: str = 'yaml'):
        """保存配置到文件"""
        path = Path(config_path)
        path.parent.mkdir(parents=True, exist_ok=True)

        data = self.to_dict()

        with open(path, 'w') as f:
            if format.lower() == 'yaml':
                yaml.dump(data, f, default_flow_style=False, sort_keys=False)
            elif format.lower() == 'json':
                json.dump(data, f, indent=2, sort_keys=False)
            else:
                raise ValueError(f"不支持的格式: {format}")

    def validate(self) -> List[str]:
        """验证配置，返回错误列表"""
        errors = []

        # 检查目录
        for dir_name, dir_path in [
            ("根目录", self.storage.root_dir),
            ("备份目录", self.storage.backup_dir),
            ("数据块存储目录", self.storage.block_store_dir)
        ]:
            path = Path(dir_path)
            if not path.exists():
                try:
                    path.mkdir(parents=True, exist_ok=True)
                except Exception as e:
                    errors.append(f"无法创建{dir_name} {dir_path}: {e}")

        # 检查数值范围
        if self.storage.block_size <= 0:
            errors.append("数据块大小必须大于0")

        if self.storage.max_cache_size <= 0:
            errors.append("最大缓存大小必须大于0")

        if self.version.default_max_versions <= 0:
            errors.append("默认最大版本数必须大于0")

        if self.version.time_interval <= 0:
            errors.append("时间间隔必须大于0")

        if self.version.min_size_change <= 0:
            errors.append("最小大小变化必须大于0")

        if self.optimization.check_interval <= 0:
            errors.append("检查间隔必须大于0")

        return errors


def create_default_config() -> SBVFSConfig:
    """创建默认配置"""
    return SBVFSConfig()


def load_config(config_path: Optional[str] = None) -> SBVFSConfig:
    """加载配置，如果文件不存在则创建默认配置"""
    if config_path:
        config_file = Path(config_path)
        if config_file.exists():
            try:
                return SBVFSConfig.load_from_file(config_path)
            except Exception as e:
                print(f"警告: 加载配置文件失败，使用默认配置: {e}")

    # 返回默认配置
    return create_default_config()