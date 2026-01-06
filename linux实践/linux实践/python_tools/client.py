#!/usr/bin/env python3
"""
智能备份与版本管理文件系统 - Python客户端模块

与C语言核心文件系统通信的客户端实现
"""

import os
import sys
import json
import socket
import struct
import time
from pathlib import Path
from typing import Dict, List, Any, Optional, Union
from dataclasses import dataclass, asdict
from enum import Enum


class SBVFSClientError(Exception):
    """客户端错误异常"""
    pass


class MessageType(Enum):
    """消息类型枚举"""
    STATUS = 1
    STATS = 2
    LIST_VERSIONS = 3
    CREATE_VERSION = 4
    DELETE_VERSION = 5
    RESTORE_VERSION = 6
    CLEANUP_BLOCKS = 7
    VERIFY_FILE = 8
    VERIFY_ALL_FILES = 9
    GET_CONFIG = 10
    SET_CONFIG = 11

    # 响应类型
    RESPONSE_SUCCESS = 100
    RESPONSE_ERROR = 101


@dataclass
class MessageHeader:
    """消息头"""
    msg_type: int
    msg_length: int
    request_id: int = 0
    flags: int = 0


@dataclass
class Response:
    """响应"""
    success: bool
    data: Dict[str, Any]
    error_message: str = ""


class SBVFSClient:
    """文件系统客户端"""

    def __init__(self, config):
        self.config = config
        self.socket = None
        self.request_id = 0
        self.connected = False
        self.timeout = config.timeout

    def connect(self) -> bool:
        """连接到文件系统"""
        try:
            if self.config.use_tcp:
                # TCP连接
                self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
                self.socket.settimeout(self.timeout)
                self.socket.connect(('localhost', self.config.rpc_port))
            else:
                # Unix socket连接
                self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                self.socket.settimeout(self.timeout)
                self.socket.connect(self.config.socket_path)

            self.connected = True
            return True

        except socket.error as e:
            raise SBVFSClientError(f"连接失败: {e}")

    def close(self):
        """关闭连接"""
        if self.socket:
            try:
                self.socket.close()
            except:
                pass
            self.socket = None
        self.connected = False

    def _send_message(self, msg_type: MessageType, data: Dict[str, Any] = None) -> Response:
        """发送消息并接收响应"""
        if not self.connected:
            if not self.connect():
                raise SBVFSClientError("未连接")

        # 准备数据
        data = data or {}
        data_bytes = json.dumps(data).encode('utf-8')

        # 构建消息头
        header = MessageHeader(
            msg_type=msg_type.value,
            msg_length=len(data_bytes),
            request_id=self.request_id
        )
        self.request_id += 1

        # 发送消息头
        header_bytes = struct.pack('!IIII',
                                   header.msg_type,
                                   header.msg_length,
                                   header.request_id,
                                   header.flags)

        try:
            self.socket.sendall(header_bytes)

            # 发送数据
            if data_bytes:
                self.socket.sendall(data_bytes)

            # 接收响应头
            header_bytes = self._recv_exact(16)
            if len(header_bytes) != 16:
                raise SBVFSClientError("接收响应头失败")

            resp_type, resp_length, resp_id, resp_flags = struct.unpack('!IIII', header_bytes)

            # 接收响应数据
            if resp_length > 0:
                data_bytes = self._recv_exact(resp_length)
                response_data = json.loads(data_bytes.decode('utf-8'))
            else:
                response_data = {}

            # 检查响应类型
            if resp_type == MessageType.RESPONSE_SUCCESS.value:
                return Response(success=True, data=response_data)
            elif resp_type == MessageType.RESPONSE_ERROR.value:
                error_msg = response_data.get('error', '未知错误')
                return Response(success=False, data=response_data, error_message=error_msg)
            else:
                raise SBVFSClientError(f"未知响应类型: {resp_type}")

        except (socket.timeout, socket.error) as e:
            raise SBVFSClientError(f"通信错误: {e}")
        except json.JSONDecodeError as e:
            raise SBVFSClientError(f"JSON解析错误: {e}")

    def _recv_exact(self, length: int) -> bytes:
        """精确接收指定长度的数据"""
        data = bytearray()
        while len(data) < length:
            chunk = self.socket.recv(length - len(data))
            if not chunk:
                break
            data.extend(chunk)
        return bytes(data)

    # ========== 公共API方法 ==========

    def get_status(self) -> Dict[str, Any]:
        """获取文件系统状态"""
        response = self._send_message(MessageType.STATUS)
        if not response.success:
            raise SBVFSClientError(f"获取状态失败: {response.error_message}")
        return response.data

    def get_stats(self) -> Dict[str, Any]:
        """获取统计信息"""
        response = self._send_message(MessageType.STATS)
        if not response.success:
            raise SBVFSClientError(f"获取统计信息失败: {response.error_message}")
        return response.data

    def list_versions(self, file_path: str) -> List[Dict[str, Any]]:
        """列出文件的所有版本"""
        response = self._send_message(MessageType.LIST_VERSIONS, {'file_path': file_path})
        if not response.success:
            raise SBVFSClientError(f"列出版本失败: {response.error_message}")
        return response.data.get('versions', [])

    def create_version(self, file_path: str) -> int:
        """为文件创建新版本"""
        response = self._send_message(MessageType.CREATE_VERSION, {'file_path': file_path})
        if not response.success:
            raise SBVFSClientError(f"创建版本失败: {response.error_message}")
        return response.data.get('version_id', 0)

    def delete_version(self, file_path: str, version_id: int) -> bool:
        """删除指定版本"""
        response = self._send_message(MessageType.DELETE_VERSION, {
            'file_path': file_path,
            'version_id': version_id
        })
        if not response.success:
            raise SBVFSClientError(f"删除版本失败: {response.error_message}")
        return response.data.get('success', False)

    def restore_version(self, file_path: str, version_id: int) -> bool:
        """恢复文件到指定版本"""
        response = self._send_message(MessageType.RESTORE_VERSION, {
            'file_path': file_path,
            'version_id': version_id
        })
        if not response.success:
            raise SBVFSClientError(f"恢复版本失败: {response.error_message}")
        return response.data.get('success', False)

    def cleanup_blocks(self) -> int:
        """清理未使用的数据块"""
        response = self._send_message(MessageType.CLEANUP_BLOCKS)
        if not response.success:
            raise SBVFSClientError(f"清理数据块失败: {response.error_message}")
        return response.data.get('cleaned_count', 0)

    def verify_file(self, file_path: str) -> bool:
        """验证文件完整性"""
        response = self._send_message(MessageType.VERIFY_FILE, {'file_path': file_path})
        if not response.success:
            raise SBVFSClientError(f"验证文件失败: {response.error_message}")
        return response.data.get('valid', False)

    def verify_all_files(self) -> Dict[str, bool]:
        """验证所有文件完整性"""
        response = self._send_message(MessageType.VERIFY_ALL_FILES)
        if not response.success:
            raise SBVFSClientError(f"验证所有文件失败: {response.error_message}")
        return response.data.get('results', {})

    def get_config(self) -> Dict[str, Any]:
        """获取当前配置"""
        response = self._send_message(MessageType.GET_CONFIG)
        if not response.success:
            raise SBVFSClientError(f"获取配置失败: {response.error_message}")
        return response.data

    def set_config(self, config: Dict[str, Any]) -> bool:
        """更新配置"""
        response = self._send_message(MessageType.SET_CONFIG, {'config': config})
        if not response.success:
            raise SBVFSClientError(f"更新配置失败: {response.error_message}")
        return response.data.get('success', False)


# ========== 命令行工具函数 ==========

def create_client(config_path: Optional[str] = None) -> SBVFSClient:
    """创建客户端实例"""
    from config import load_config
    config = load_config(config_path)
    return SBVFSClient(config.communication)


def test_connection(config_path: Optional[str] = None) -> bool:
    """测试连接"""
    try:
        client = create_client(config_path)
        client.connect()
        status = client.get_status()
        print(f"连接成功: {status}")
        client.close()
        return True
    except SBVFSClientError as e:
        print(f"连接测试失败: {e}")
        return False


if __name__ == "__main__":
    # 简单的命令行测试
    import argparse

    parser = argparse.ArgumentParser(description="测试客户端连接")
    parser.add_argument("-c", "--config", help="配置文件路径")
    parser.add_argument("--test", action="store_true", help="测试连接")

    args = parser.parse_args()

    if args.test:
        success = test_connection(args.config)
        sys.exit(0 if success else 1)
    else:
        parser.print_help()