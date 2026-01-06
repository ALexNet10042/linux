/**
 * 智能备份与版本管理文件系统 - 通信服务器头文件
 *
 * 处理与Python管理工具的socket通信
 */

#ifndef SBVFS_SERVER_H
#define SBVFS_SERVER_H

#include "sbvfs.h"
#include <stdbool.h>

/* 消息类型定义（与Python端保持一致） */
typedef enum {
    MSG_STATUS = 1,
    MSG_STATS = 2,
    MSG_LIST_VERSIONS = 3,
    MSG_CREATE_VERSION = 4,
    MSG_DELETE_VERSION = 5,
    MSG_RESTORE_VERSION = 6,
    MSG_CLEANUP_BLOCKS = 7,
    MSG_VERIFY_FILE = 8,
    MSG_VERIFY_ALL_FILES = 9,
    MSG_GET_CONFIG = 10,
    MSG_SET_CONFIG = 11,

    MSG_RESPONSE_SUCCESS = 100,
    MSG_RESPONSE_ERROR = 101
} message_type_t;

/* 消息头 */
typedef struct {
    uint32_t msg_type;
    uint32_t msg_length;
    uint32_t request_id;
    uint32_t flags;
} message_header_t;

/* 客户端连接信息 */
typedef struct {
    int fd;                     // 客户端socket文件描述符
    sbvfs_state_t *state;       // 文件系统状态
    pthread_t thread;           // 客户端处理线程
    bool active;                // 连接是否活跃
} client_connection_t;

/* 服务器状态 */
typedef struct {
    int server_fd;              // 服务器socket文件描述符
    sbvfs_state_t *state;       // 文件系统状态
    pthread_t accept_thread;    // 接受连接线程
    bool running;               // 服务器是否运行

    client_connection_t *clients;   // 客户端连接数组
    size_t client_count;        // 客户端数量
    size_t max_clients;         // 最大客户端数

    pthread_mutex_t lock;       // 服务器锁
} sbvfs_server_t;

/* ========== 服务器API ========== */

/**
 * 初始化通信服务器
 * @param state 文件系统状态
 * @param socket_path Unix socket路径
 * @return 服务器实例，失败返回NULL
 */
sbvfs_server_t* server_init(sbvfs_state_t *state, const char *socket_path);

/**
 * 启动服务器
 * @param server 服务器实例
 * @return 成功返回0，失败返回错误码
 */
int server_start(sbvfs_server_t *server);

/**
 * 停止服务器
 * @param server 服务器实例
 */
void server_stop(sbvfs_server_t *server);

/**
 * 销毁服务器
 * @param server 服务器实例
 */
void server_destroy(sbvfs_server_t *server);

/* ========== 消息处理函数 ========== */

/**
 * 处理客户端消息
 * @param client_fd 客户端文件描述符
 * @param state 文件系统状态
 */
void handle_client_message(int client_fd, sbvfs_state_t *state);

/**
 * 发送响应
 * @param client_fd 客户端文件描述符
 * @param msg_type 消息类型
 * @param data JSON格式数据字符串
 * @param request_id 请求ID
 * @return 成功返回0，失败返回错误码
 */
int send_response(int client_fd, message_type_t msg_type,
                  const char *data, uint32_t request_id);

/**
 * 发送成功响应
 * @param client_fd 客户端文件描述符
 * @param data JSON格式数据字符串
 * @param request_id 请求ID
 * @return 成功返回0，失败返回错误码
 */
int send_success_response(int client_fd, const char *data, uint32_t request_id);

/**
 * 发送错误响应
 * @param client_fd 客户端文件描述符
 * @param error_msg 错误消息
 * @param request_id 请求ID
 * @return 成功返回0，失败返回错误码
 */
int send_error_response(int client_fd, const char *error_msg, uint32_t request_id);

/* ========== 消息处理辅助函数 ========== */

/**
 * 处理状态请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 */
void handle_status_request(sbvfs_state_t *state, int client_fd, uint32_t request_id);

/**
 * 处理统计信息请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 */
void handle_stats_request(sbvfs_state_t *state, int client_fd, uint32_t request_id);

/**
 * 处理列出版本请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 * @param json_data 请求数据（JSON格式）
 */
void handle_list_versions_request(sbvfs_state_t *state, int client_fd,
                                  uint32_t request_id, const char *json_data);

/**
 * 处理创建版本请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 * @param json_data 请求数据（JSON格式）
 */
void handle_create_version_request(sbvfs_state_t *state, int client_fd,
                                   uint32_t request_id, const char *json_data);

/**
 * 处理删除版本请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 * @param json_data 请求数据（JSON格式）
 */
void handle_delete_version_request(sbvfs_state_t *state, int client_fd,
                                   uint32_t request_id, const char *json_data);

/**
 * 处理恢复版本请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 * @param json_data 请求数据（JSON格式）
 */
void handle_restore_version_request(sbvfs_state_t *state, int client_fd,
                                    uint32_t request_id, const char *json_data);

/**
 * 处理清理数据块请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 */
void handle_cleanup_blocks_request(sbvfs_state_t *state, int client_fd,
                                   uint32_t request_id);

/**
 * 处理验证文件请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 * @param json_data 请求数据（JSON格式）
 */
void handle_verify_file_request(sbvfs_state_t *state, int client_fd,
                                uint32_t request_id, const char *json_data);

/**
 * 处理验证所有文件请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 */
void handle_verify_all_files_request(sbvfs_state_t *state, int client_fd,
                                     uint32_t request_id);

/**
 * 处理获取配置请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 */
void handle_get_config_request(sbvfs_state_t *state, int client_fd,
                               uint32_t request_id);

/**
 * 处理设置配置请求
 * @param state 文件系统状态
 * @param client_fd 客户端文件描述符
 * @param request_id 请求ID
 * @param json_data 请求数据（JSON格式）
 */
void handle_set_config_request(sbvfs_state_t *state, int client_fd,
                               uint32_t request_id, const char *json_data);

/* ========== JSON辅助函数 ========== */

/**
 * 创建JSON响应字符串
 * @param format JSON格式字符串
 * @param ... 参数
 * @return JSON字符串，需要调用者释放
 */
char* create_json_response(const char *format, ...);

/**
 * 从JSON数据中获取字符串字段
 * @param json_data JSON数据
 * @param field_name 字段名
 * @param buffer 输出缓冲区
 * @param buffer_size 缓冲区大小
 * @return 成功返回0，失败返回错误码
 */
int get_json_string_field(const char *json_data, const char *field_name,
                          char *buffer, size_t buffer_size);

/**
 * 从JSON数据中获取整数字段
 * @param json_data JSON数据
 * @param field_name 字段名
 * @param value 输出值
 * @return 成功返回0，失败返回错误码
 */
int get_json_int_field(const char *json_data, const char *field_name, int *value);

/**
 * 从JSON数据中获取64位整数字段
 * @param json_data JSON数据
 * @param field_name 字段名
 * @param value 输出值
 * @return 成功返回0，失败返回错误码
 */
int get_json_int64_field(const char *json_data, const char *field_name, int64_t *value);

#endif /* SBVFS_SERVER_H */