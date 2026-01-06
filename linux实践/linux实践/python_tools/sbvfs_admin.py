#!/usr/bin/env python3
"""
智能备份与版本管理文件系统 - Python管理工具主程序
"""

import os
import sys
import argparse
import json
import yaml
from pathlib import Path
from typing import List, Dict, Any, Optional

# 添加当前目录到Python路径
sys.path.insert(0, str(Path(__file__).parent))

from config import SBVFSConfig, load_config, BackupPolicy, CompressionAlgorithm
from client import SBVFSClient, SBVFSClientError


class SBVFSAdmin:
    """文件系统管理工具"""

    def __init__(self, config_path: Optional[str] = None):
        self.config = load_config(config_path)
        self.client = None

    def connect(self) -> bool:
        """连接到文件系统"""
        try:
            self.client = SBVFSClient(self.config.communication)
            return True
        except SBVFSClientError as e:
            print(f"连接失败: {e}")
            return False

    def disconnect(self):
        """断开连接"""
        if self.client:
            self.client.close()

    def run_command(self, command: str, args: Dict[str, Any]) -> int:
        """运行命令"""
        if not self.connect():
            return 1

        try:
            if command == "status":
                return self.cmd_status(args)
            elif command == "stats":
                return self.cmd_stats(args)
            elif command == "versions":
                return self.cmd_versions(args)
            elif command == "restore":
                return self.cmd_restore(args)
            elif command == "cleanup":
                return self.cmd_cleanup(args)
            elif command == "verify":
                return self.cmd_verify(args)
            elif command == "config":
                return self.cmd_config(args)
            else:
                print(f"未知命令: {command}")
                return 1
        except SBVFSClientError as e:
            print(f"命令执行失败: {e}")
            return 1
        finally:
            self.disconnect()

    def cmd_status(self, args: Dict[str, Any]) -> int:
        """显示文件系统状态"""
        status = self.client.get_status()
        print("文件系统状态:")
        print(f"  运行状态: {'运行中' if status['running'] else '停止'}")
        print(f"  挂载点: {status.get('mountpoint', '未知')}")
        print(f"  启动时间: {status.get('start_time', '未知')}")
        print(f"  运行时间: {status.get('uptime', '未知')}秒")
        return 0

    def cmd_stats(self, args: Dict[str, Any]) -> int:
        """显示统计信息"""
        stats = self.client.get_stats()

        print("存储统计信息:")
        print(f"  总文件数: {stats.get('total_files', 0)}")
        print(f"  总版本数: {stats.get('total_versions', 0)}")
        print(f"  总数据块数: {stats.get('total_blocks', 0)}")
        print(f"  去重节省空间: {self._format_bytes(stats.get('dedup_saved_bytes', 0))}")

        if 'file_count' in stats and 'block_count' in stats:
            print(f"  活动文件数: {stats['file_count']}")
            print(f"  活动数据块数: {stats['block_count']}")

        # 显示存储使用情况
        if 'storage_usage' in stats:
            usage = stats['storage_usage']
            print(f"  存储使用情况:")
            print(f"    根目录: {self._format_bytes(usage.get('root_usage', 0))}")
            print(f"    备份目录: {self._format_bytes(usage.get('backup_usage', 0))}")
            print(f"    数据块存储: {self._format_bytes(usage.get('block_usage', 0))}")

        return 0

    def cmd_versions(self, args: Dict[str, Any]) -> int:
        """管理文件版本"""
        file_path = args.get("file")
        if not file_path:
            print("错误: 需要指定文件路径")
            return 1

        action = args.get("action", "list")

        if action == "list":
            versions = self.client.list_versions(file_path)
            if not versions:
                print(f"文件 '{file_path}' 没有版本历史")
                return 0

            print(f"文件 '{file_path}' 的版本历史:")
            for version in versions:
                print(f"  版本 {version['version_id']}:")
                print(f"    创建时间: {version['create_time']}")
                print(f"    文件大小: {self._format_bytes(version['file_size'])}")
                print(f"    压缩算法: {version.get('compression', '无')}")
                print()

        elif action == "create":
            version_id = self.client.create_version(file_path)
            print(f"为文件 '{file_path}' 创建版本 {version_id}")

        elif action == "delete":
            version_id = args.get("version_id")
            if not version_id:
                print("错误: 需要指定版本ID")
                return 1

            if self.client.delete_version(file_path, version_id):
                print(f"删除文件 '{file_path}' 的版本 {version_id}")
            else:
                print(f"删除版本失败")

        else:
            print(f"未知操作: {action}")
            return 1

        return 0

    def cmd_restore(self, args: Dict[str, Any]) -> int:
        """恢复文件版本"""
        file_path = args.get("file")
        version_id = args.get("version_id")

        if not file_path or not version_id:
            print("错误: 需要指定文件路径和版本ID")
            return 1

        if self.client.restore_version(file_path, version_id):
            print(f"已将文件 '{file_path}' 恢复到版本 {version_id}")
        else:
            print(f"恢复版本失败")

        return 0

    def cmd_cleanup(self, args: Dict[str, Any]) -> int:
        """清理未使用的数据块"""
        dry_run = args.get("dry_run", False)

        if dry_run:
            print("模拟清理未使用的数据块...")
            stats = self.client.get_stats()
            total_blocks = stats.get('total_blocks', 0)
            active_blocks = stats.get('block_count', 0)
            unused_blocks = total_blocks - active_blocks

            print(f"  总数据块数: {total_blocks}")
            print(f"  活动数据块数: {active_blocks}")
            print(f"  未使用数据块数: {unused_blocks}")

            if unused_blocks > 0:
                print(f"  可以清理 {unused_blocks} 个数据块")
            else:
                print("  没有需要清理的数据块")

        else:
            print("清理未使用的数据块...")
            cleaned_count = self.client.cleanup_blocks()
            print(f"已清理 {cleaned_count} 个未使用的数据块")

        return 0

    def cmd_verify(self, args: Dict[str, Any]) -> int:
        """验证文件完整性"""
        file_path = args.get("file")

        if file_path:
            # 验证单个文件
            if self.client.verify_file(file_path):
                print(f"文件 '{file_path}' 完整性验证通过")
            else:
                print(f"文件 '{file_path}' 完整性验证失败，可能已损坏")
                return 1
        else:
            # 验证所有文件
            print("验证所有文件完整性...")
            results = self.client.verify_all_files()

            total_files = len(results)
            corrupted_files = [f for f, valid in results.items() if not valid]

            print(f"验证完成:")
            print(f"  总文件数: {total_files}")
            print(f"  损坏文件数: {len(corrupted_files)}")

            if corrupted_files:
                print("损坏的文件:")
                for file_path in corrupted_files:
                    print(f"  {file_path}")
                return 1

        return 0

    def cmd_config(self, args: Dict[str, Any]) -> int:
        """管理配置"""
        action = args.get("action", "show")

        if action == "show":
            # 显示当前配置
            print("当前配置:")
            config_dict = self.config.to_dict()
            if args.get("format") == "json":
                print(json.dumps(config_dict, indent=2, ensure_ascii=False))
            else:
                self._print_config_tree(config_dict)

        elif action == "save":
            # 保存配置到文件
            output_path = args.get("output", "sbvfs_config.yaml")
            format = args.get("format", "yaml")

            try:
                self.config.save_to_file(output_path, format)
                print(f"配置已保存到: {output_path}")
            except Exception as e:
                print(f"保存配置失败: {e}")
                return 1

        elif action == "validate":
            # 验证配置
            errors = self.config.validate()
            if errors:
                print("配置验证失败:")
                for error in errors:
                    print(f"  - {error}")
                return 1
            else:
                print("配置验证通过")

        else:
            print(f"未知操作: {action}")
            return 1

        return 0

    def _format_bytes(self, bytes_size: int) -> str:
        """格式化字节大小"""
        for unit in ['B', 'KB', 'MB', 'GB', 'TB']:
            if bytes_size < 1024.0:
                return f"{bytes_size:.2f} {unit}"
            bytes_size /= 1024.0
        return f"{bytes_size:.2f} PB"

    def _print_config_tree(self, config_dict: Dict[str, Any], indent: int = 0):
        """以树形结构打印配置"""
        for key, value in config_dict.items():
            if isinstance(value, dict):
                print(" " * indent + f"{key}:")
                self._print_config_tree(value, indent + 2)
            else:
                print(" " * indent + f"{key}: {value}")


def main():
    """主函数"""
    parser = argparse.ArgumentParser(
        description="智能备份与版本管理文件系统管理工具",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
示例:
  %(prog)s status
  %(prog)s stats
  %(prog)s versions /path/to/file
  %(prog)s versions /path/to/file --action create
  %(prog)s restore /path/to/file --version 12345
  %(prog)s cleanup
  %(prog)s verify /path/to/file
  %(prog)s config --action show --format json
        """
    )

    parser.add_argument(
        "-c", "--config",
        help="配置文件路径"
    )

    # 子命令
    subparsers = parser.add_subparsers(dest="command", help="可用命令")

    # status命令
    status_parser = subparsers.add_parser("status", help="显示文件系统状态")

    # stats命令
    stats_parser = subparsers.add_parser("stats", help="显示统计信息")

    # versions命令
    versions_parser = subparsers.add_parser("versions", help="管理文件版本")
    versions_parser.add_argument("file", help="文件路径")
    versions_parser.add_argument("--action", choices=["list", "create", "delete"],
                               default="list", help="操作类型")
    versions_parser.add_argument("--version-id", help="版本ID（用于delete操作）")

    # restore命令
    restore_parser = subparsers.add_parser("restore", help="恢复文件版本")
    restore_parser.add_argument("file", help="文件路径")
    restore_parser.add_argument("--version-id", required=True, help="版本ID")

    # cleanup命令
    cleanup_parser = subparsers.add_parser("cleanup", help="清理未使用的数据块")
    cleanup_parser.add_argument("--dry-run", action="store_true",
                              help="模拟运行，不实际删除")

    # verify命令
    verify_parser = subparsers.add_parser("verify", help="验证文件完整性")
    verify_parser.add_argument("file", nargs="?", help="文件路径（为空则验证所有文件）")

    # config命令
    config_parser = subparsers.add_parser("config", help="管理配置")
    config_parser.add_argument("--action", choices=["show", "save", "validate"],
                             default="show", help="操作类型")
    config_parser.add_argument("--output", help="输出文件路径（用于save操作）")
    config_parser.add_argument("--format", choices=["yaml", "json"],
                             default="yaml", help="输出格式")

    args = parser.parse_args()

    if not args.command:
        parser.print_help()
        return 1

    # 创建管理工具实例
    admin = SBVFSAdmin(args.config)

    # 准备命令参数
    cmd_args = vars(args).copy()
    del cmd_args['command']
    del cmd_args['config']

    # 运行命令
    return admin.run_command(args.command, cmd_args)


if __name__ == "__main__":
    sys.exit(main())