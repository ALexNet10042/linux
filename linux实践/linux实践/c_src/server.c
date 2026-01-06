/**
 * 智能备份与版本管理文件系统 - 通信服务器实现
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <arpa/inet.h>
#include <netinet/in.h>

#include "../include/server.h"
#include "../include/sbvfs.h"

/* ========== 内部辅助函数 ========== */

static void* client_handler_thread(void *arg) {
    client_connection_t *client = (client_connection_t*)arg;
    handle_client_message(client->fd, client->state);
    close(client->fd);
    client->active = false;
    return NULL;
}

static void* accept_connections_thread(void *arg) {
    sbvfs_server_t *server = (sbvfs_server_t*)arg;

    while (server->running) {
        struct sockaddr_un client_addr;
        socklen_t client_len = sizeof(client_addr);

        int client_fd = accept(server->server_fd,
                               (struct sockaddr*)&client_addr,
                               &client_len);

        if (client_fd < 0) {
            if (server->running) {
                perror("accept失败");
            }
            continue;
        }

        // 创建客户端连接
        pthread_mutex_lock(&server->lock);

        // 扩展客户端数组（如果需要）
        if (server->client_count >= server->max_clients) {
            size_t new_max = server->max_clients * 2;
            client_connection_t *new_clients = realloc(server->clients,
                                                      new_max * sizeof(client_connection_t));
            if (!new_clients) {
                pthread_mutex_unlock(&server->lock);
                close(client_fd);
                continue;
            }
            server->clients = new_clients;
            server->max_clients = new_max;
        }

        // 初始化客户端连接
        client_connection_t *client = &server->clients[server->client_count];
        client->fd = client_fd;
        client->state = server->state;
        client->active = true;

        // 创建客户端处理线程
        if (pthread_create(&client->thread, NULL,
                          client_handler_thread, client) != 0) {
            pthread_mutex_unlock(&server->lock);
            close(client_fd);
            continue;
        }

        server->client_count++;
        pthread_mutex_unlock(&server->lock);
    }

    return NULL;
}

/* ========== 服务器API实现 ========== */

sbvfs_server_t* server_init(sbvfs_state_t *state, const char *socket_path) {
    sbvfs_server_t *server = calloc(1, sizeof(sbvfs_server_t));
    if (!server) {
        return NULL;
    }

    server->state = state;
    server->running = false;

    // 创建Unix socket
    server->server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server->server_fd < 0) {
        perror("创建socket失败");
        free(server);
        return NULL;
    }

    // 绑定socket
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);

    // 删除已存在的socket文件
    unlink(socket_path);

    if (bind(server->server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("绑定socket失败");
        close(server->server_fd);
        free(server);
        return NULL;
    }

    // 监听
    if (listen(server->server_fd, 10) < 0) {
        perror("监听socket失败");
        close(server->server_fd);
        free(server);
        return NULL;
    }

    // 初始化客户端数组
    server->max_clients = 10;
    server->clients = malloc(server->max_clients * sizeof(client_connection_t));
    if (!server->clients) {
        close(server->server_fd);
        free(server);
        return NULL;
    }
    server->client_count = 0;

    // 初始化锁
    pthread_mutex_init(&server->lock, NULL);

    return server;
}

int server_start(sbvfs_server_t *server) {
    if (!server || server->running) {
        return -1;
    }

    server->running = true;

    // 创建接受连接线程
    if (pthread_create(&server->accept_thread, NULL,
                      accept_connections_thread, server) != 0) {
        server->running = false;
        return -1;
    }

    return 0;
}

void server_stop(sbvfs_server_t *server) {
    if (!server || !server->running) {
        return;
    }

    server->running = false;

    // 关闭服务器socket（这会中断accept调用）
    close(server->server_fd);

    // 等待接受连接线程结束
    pthread_join(server->accept_thread, NULL);

    // 等待所有客户端线程结束
    pthread_mutex_lock(&server->lock);
    for (size_t i = 0; i < server->client_count; i++) {
        if (server->clients[i].active) {
            close(server->clients[i].fd);
            pthread_join(server->clients[i].thread, NULL);
        }
    }
    pthread_mutex_unlock(&server->lock);
}

void server_destroy(sbvfs_server_t *server) {
    if (!server) {
        return;
    }

    server_stop(server);

    free(server->clients);
    pthread_mutex_destroy(&server->lock);

    // 删除socket文件
    struct sockaddr_un addr;
    socklen_t len = sizeof(addr);
    if (getsockname(server->server_fd, (struct sockaddr*)&addr, &len) == 0) {
        unlink(addr.sun_path);
    }

    free(server);
}

/* ========== 消息处理实现 ========== */

void handle_client_message(int client_fd, sbvfs_state_t *state) {
    char buffer[4096];
    ssize_t bytes_read;

    while (1) {
        // 读取消息头
        message_header_t header;
        bytes_read = recv(client_fd, &header, sizeof(header), 0);

        if (bytes_read <= 0) {
            break;
        }

        if (bytes_read != sizeof(header)) {
            // 协议错误
            break;
        }

        // 转换字节序（如果需要）
        header.msg_type = ntohl(header.msg_type);
        header.msg_length = ntohl(header.msg_length);
        header.request_id = ntohl(header.request_id);
        header.flags = ntohl(header.flags);

        // 读取消息数据
        char *json_data = NULL;
        if (header.msg_length > 0) {
            if (header.msg_length > 1024 * 1024) { // 限制1MB
                send_error_response(client_fd, "消息太大", header.request_id);
                break;
            }

            json_data = malloc(header.msg_length + 1);
            if (!json_data) {
                send_error_response(client_fd, "内存不足", header.request_id);
                break;
            }

            bytes_read = recv(client_fd, json_data, header.msg_length, 0);
            if (bytes_read != header.msg_length) {
                free(json_data);
                break;
            }
            json_data[header.msg_length] = '\0';
        }

        // 处理消息
        switch (header.msg_type) {
            case MSG_STATUS:
                handle_status_request(state, client_fd, header.request_id);
                break;

            case MSG_STATS:
                handle_stats_request(state, client_fd, header.request_id);
                break;

            case MSG_LIST_VERSIONS:
                handle_list_versions_request(state, client_fd, header.request_id, json_data);
                break;

            case MSG_CREATE_VERSION:
                handle_create_version_request(state, client_fd, header.request_id, json_data);
                break;

            case MSG_DELETE_VERSION:
                handle_delete_version_request(state, client_fd, header.request_id, json_data);
                break;

            case MSG_RESTORE_VERSION:
                handle_restore_version_request(state, client_fd, header.request_id, json_data);
                break;

            case MSG_CLEANUP_BLOCKS:
                handle_cleanup_blocks_request(state, client_fd, header.request_id);
                break;

            case MSG_VERIFY_FILE:
                handle_verify_file_request(state, client_fd, header.request_id, json_data);
                break;

            case MSG_VERIFY_ALL_FILES:
                handle_verify_all_files_request(state, client_fd, header.request_id);
                break;

            case MSG_GET_CONFIG:
                handle_get_config_request(state, client_fd, header.request_id);
                break;

            case MSG_SET_CONFIG:
                handle_set_config_request(state, client_fd, header.request_id, json_data);
                break;

            default:
                send_error_response(client_fd, "未知消息类型", header.request_id);
                break;
        }

        if (json_data) {
            free(json_data);
        }
    }
}

int send_response(int client_fd, message_type_t msg_type,
                  const char *data, uint32_t request_id) {
    message_header_t header;
    header.msg_type = htonl(msg_type);
    header.request_id = htonl(request_id);
    header.flags = 0;

    if (data) {
        header.msg_length = htonl(strlen(data));
    } else {
        header.msg_length = 0;
    }

    // 发送消息头
    if (send(client_fd, &header, sizeof(header), 0) != sizeof(header)) {
        return -1;
    }

    // 发送数据
    if (data && header.msg_length > 0) {
        if (send(client_fd, data, strlen(data), 0) != strlen(data)) {
            return -1;
        }
    }

    return 0;
}

int send_success_response(int client_fd, const char *data, uint32_t request_id) {
    return send_response(client_fd, MSG_RESPONSE_SUCCESS, data, request_id);
}

int send_error_response(int client_fd, const char *error_msg, uint32_t request_id) {
    char json_buffer[512];
    snprintf(json_buffer, sizeof(json_buffer),
             "{\"error\": \"%s\"}", error_msg);
    return send_response(client_fd, MSG_RESPONSE_ERROR, json_buffer, request_id);
}

/* ========== 消息处理函数实现 ========== */

void handle_status_request(sbvfs_state_t *state, int client_fd, uint32_t request_id) {
    char response[512];
    snprintf(response, sizeof(response),
             "{\"running\": true, \"mountpoint\": \"TODO\", "
             "\"start_time\": %ld, \"uptime\": %ld}",
             (long)time(NULL) - 3600, (long)3600);

    send_success_response(client_fd, response, request_id);
}

void handle_stats_request(sbvfs_state_t *state, int client_fd, uint32_t request_id) {
    char stats_json[1024];
    sbvfs_get_stats(state, stats_json, sizeof(stats_json));
    send_success_response(client_fd, stats_json, request_id);
}

void handle_list_versions_request(sbvfs_state_t *state, int client_fd,
                                  uint32_t request_id, const char *json_data) {
    if (!json_data) {
        send_error_response(client_fd, "无效请求数据", request_id);
        return;
    }

    // 简单解析文件路径
    char file_path[SBVFS_MAX_PATH_LEN];
    if (sscanf(json_data, "{\"file_path\": \"%[^\"]\"}", file_path) != 1) {
        send_error_response(client_fd, "无法解析文件路径", request_id);
        return;
    }

    size_t count = 0;
    file_version_t *versions = sbvfs_list_versions(file_path, state, &count);

    if (!versions) {
        send_success_response(client_fd, "{\"versions\": []}", request_id);
        return;
    }

    // 构建JSON响应
    char *json_response = malloc(4096);
    if (!json_response) {
        free(versions);
        send_error_response(client_fd, "内存不足", request_id);
        return;
    }

    char *ptr = json_response;
    ptr += sprintf(ptr, "{\"versions\": [");

    for (size_t i = 0; i < count; i++) {
        if (i > 0) {
            ptr += sprintf(ptr, ",");
        }
        ptr += sprintf(ptr,
                      "{\"version_id\": %lu, \"create_time\": %ld, "
                      "\"file_size\": %lu}",
                      versions[i].version_id,
                      (long)versions[i].create_time,
                      versions[i].file_size);
    }

    ptr += sprintf(ptr, "]}");

    send_success_response(client_fd, json_response, request_id);

    free(json_response);
    free(versions);
}

void handle_create_version_request(sbvfs_state_t *state, int client_fd,
                                   uint32_t request_id, const char *json_data) {
    if (!json_data) {
        send_error_response(client_fd, "无效请求数据", request_id);
        return;
    }

    char file_path[SBVFS_MAX_PATH_LEN];
    if (sscanf(json_data, "{\"file_path\": \"%[^\"]\"}", file_path) != 1) {
        send_error_response(client_fd, "无法解析文件路径", request_id);
        return;
    }

    uint64_t version_id = sbvfs_create_version(file_path, state);

    char response[256];
    if (version_id > 0) {
        snprintf(response, sizeof(response),
                 "{\"version_id\": %lu, \"success\": true}", version_id);
        send_success_response(client_fd, response, request_id);
    } else {
        snprintf(response, sizeof(response),
                 "{\"success\": false, \"error\": \"创建版本失败\"}");
        send_success_response(client_fd, response, request_id);
    }
}

void handle_delete_version_request(sbvfs_state_t *state, int client_fd,
                                   uint32_t request_id, const char *json_data) {
    // TODO: 实现删除版本
    send_error_response(client_fd, "尚未实现", request_id);
}

void handle_restore_version_request(sbvfs_state_t *state, int client_fd,
                                    uint32_t request_id, const char *json_data) {
    // TODO: 实现恢复版本
    send_error_response(client_fd, "尚未实现", request_id);
}

void handle_cleanup_blocks_request(sbvfs_state_t *state, int client_fd,
                                   uint32_t request_id) {
    size_t cleaned = sbvfs_cleanup_blocks(state);
    char response[256];
    snprintf(response, sizeof(response),
             "{\"cleaned_count\": %zu, \"success\": true}", cleaned);
    send_success_response(client_fd, response, request_id);
}

void handle_verify_file_request(sbvfs_state_t *state, int client_fd,
                                uint32_t request_id, const char *json_data) {
    if (!json_data) {
        send_error_response(client_fd, "无效请求数据", request_id);
        return;
    }

    char file_path[SBVFS_MAX_PATH_LEN];
    if (sscanf(json_data, "{\"file_path\": \"%[^\"]\"}", file_path) != 1) {
        send_error_response(client_fd, "无法解析文件路径", request_id);
        return;
    }

    bool valid = sbvfs_verify_file(file_path, state);
    char response[256];
    snprintf(response, sizeof(response),
             "{\"valid\": %s, \"file_path\": \"%s\"}",
             valid ? "true" : "false", file_path);
    send_success_response(client_fd, response, request_id);
}

void handle_verify_all_files_request(sbvfs_state_t *state, int client_fd,
                                     uint32_t request_id) {
    size_t corrupted_count = sbvfs_verify_all_files(state);
    char response[256];
    snprintf(response, sizeof(response),
             "{\"corrupted_count\": %zu, \"success\": true}", corrupted_count);
    send_success_response(client_fd, response, request_id);
}

void handle_get_config_request(sbvfs_state_t *state, int client_fd,
                               uint32_t request_id) {
    // TODO: 实现获取配置
    send_error_response(client_fd, "尚未实现", request_id);
}

void handle_set_config_request(sbvfs_state_t *state, int client_fd,
                               uint32_t request_id, const char *json_data) {
    // TODO: 实现设置配置
    send_error_response(client_fd, "尚未实现", request_id);
}

/* ========== JSON辅助函数实现 ========== */

char* create_json_response(const char *format, ...) {
    va_list args;
    va_start(args, format);

    // 确定所需缓冲区大小
    va_list args_copy;
    va_copy(args_copy, args);
    int size = vsnprintf(NULL, 0, format, args_copy);
    va_end(args_copy);

    if (size < 0) {
        va_end(args);
        return NULL;
    }

    char *buffer = malloc(size + 1);
    if (!buffer) {
        va_end(args);
        return NULL;
    }

    vsnprintf(buffer, size + 1, format, args);
    va_end(args);

    return buffer;
}

int get_json_string_field(const char *json_data, const char *field_name,
                          char *buffer, size_t buffer_size) {
    // 简化实现：使用sscanf
    char pattern[256];
    snprintf(pattern, sizeof(pattern), "\"%s\": \"%%[^\"]\"", field_name);

    if (sscanf(json_data, pattern, buffer) == 1) {
        return 0;
    }

    // 尝试不带引号的字符串
    snprintf(pattern, sizeof(pattern), "\"%s\": %%s", field_name);
    if (sscanf(json_data, pattern, buffer) == 1) {
        // 移除可能的引号
        size_t len = strlen(buffer);
        if (len >= 2 && buffer[0] == '"' && buffer[len-1] == '"') {
            memmove(buffer, buffer + 1, len - 2);
            buffer[len - 2] = '\0';
        }
        return 0;
    }

    return -1;
}

int get_json_int_field(const char *json_data, const char *field_name, int *value) {
    char pattern[256];
    snprintf(pattern, sizeof(pattern), "\"%s\": %%d", field_name);

    if (sscanf(json_data, pattern, value) == 1) {
        return 0;
    }

    return -1;
}

int get_json_int64_field(const char *json_data, const char *field_name, int64_t *value) {
    char pattern[256];
    snprintf(pattern, sizeof(pattern), "\"%s\": %%ld", field_name);

    if (sscanf(json_data, pattern, value) == 1) {
        return 0;
    }

    return -1;
}