/**
 * 智能备份与版本管理文件系统 - C语言核心头文件
 *
 * 定义文件系统的核心数据结构和接口
 */

#ifndef SBVFS_H
#define SBVFS_H

#include <stdint.h>
#include <stdbool.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fuse.h>

/* 版本管理相关常量 */
#define SBVFS_MAX_VERSIONS 1000
#define SBVFS_DEFAULT_BLOCK_SIZE 4096
#define SBVFS_MAX_PATH_LEN 4096

/* 压缩算法类型 */
typedef enum {
    COMPRESS_NONE = 0,
    COMPRESS_ZLIB,
    COMPRESS_LZMA,
    COMPRESS_GZIP
} compress_algorithm_t;

/* 备份策略类型 */
typedef enum {
    POLICY_TIME_BASED = 0,    // 基于时间间隔
    POLICY_SIZE_BASED,        // 基于大小变化
    POLICY_MANUAL,            // 手动触发
    POLICY_AUTO               // 自动智能策略
} backup_policy_t;

/* 文件版本信息 */
typedef struct {
    uint64_t version_id;      // 版本ID
    time_t create_time;       // 创建时间
    uint64_t file_size;       // 文件大小
    char hash[65];            // SHA256哈希值
    char *backup_path;        // 备份文件路径
    compress_algorithm_t compression; // 压缩算法
} file_version_t;

/* 文件元数据 */
typedef struct {
    char path[SBVFS_MAX_PATH_LEN];  // 文件路径
    struct stat st;                  // 文件状态
    file_version_t *versions;        // 版本数组
    size_t version_count;            // 版本数量
    size_t max_versions;             // 最大版本数
    backup_policy_t policy;          // 备份策略
    uint64_t last_backup_time;       // 最后备份时间
    uint64_t last_backup_size;       // 最后备份大小
} file_metadata_t;

/* 数据块信息（用于去重存储） */
typedef struct {
    char hash[65];                  // 数据块哈希值
    size_t size;                    // 数据块大小
    size_t ref_count;               // 引用计数
    time_t last_access;             // 最后访问时间
    char *storage_path;             // 存储路径
    compress_algorithm_t compression; // 压缩算法
} data_block_t;

/* 文件系统配置 */
typedef struct {
    char root_dir[SBVFS_MAX_PATH_LEN];      // 根目录
    char backup_dir[SBVFS_MAX_PATH_LEN];    // 备份目录
    char block_store_dir[SBVFS_MAX_PATH_LEN]; // 数据块存储目录

    size_t block_size;                      // 数据块大小
    size_t max_cache_size;                  // 最大缓存大小

    backup_policy_t default_policy;         // 默认备份策略
    size_t default_max_versions;            // 默认最大版本数
    uint64_t time_interval;                 // 时间间隔（秒）
    uint64_t min_size_change;               // 最小大小变化（字节）

    bool enable_compression;                // 启用压缩
    compress_algorithm_t compression_alg;   // 压缩算法

    bool enable_deduplication;              // 启用去重
    bool enable_integrity_check;            // 启用完整性检查
    uint64_t check_interval;                // 检查间隔（秒）
} sbvfs_config_t;

/* 文件系统状态 */
typedef struct {
    sbvfs_config_t config;                  // 配置信息

    // 元数据管理
    file_metadata_t *file_metadata;         // 文件元数据数组
    size_t file_count;                      // 文件数量
    size_t max_files;                       // 最大文件数

    // 数据块管理
    data_block_t *blocks;                   // 数据块数组
    size_t block_count;                     // 数据块数量
    size_t max_blocks;                      // 最大数据块数

    // 统计信息
    uint64_t total_files;                   // 总文件数
    uint64_t total_versions;                // 总版本数
    uint64_t total_blocks;                  // 总数据块数
    uint64_t dedup_saved;                   // 去重节省的空间

    // 锁和同步
    pthread_mutex_t metadata_lock;          // 元数据锁
    pthread_mutex_t block_lock;             // 数据块锁

    // 后台线程
    pthread_t cleanup_thread;               // 清理线程
    pthread_t integrity_thread;             // 完整性检查线程
    bool running;                           // 运行标志
} sbvfs_state_t;

/* ========== 核心API函数 ========== */

/**
 * 初始化文件系统
 * @param config_path 配置文件路径
 * @return 文件系统状态指针，失败返回NULL
 */
sbvfs_state_t* sbvfs_init(const char *config_path);

/**
 * 销毁文件系统
 * @param state 文件系统状态
 */
void sbvfs_destroy(sbvfs_state_t *state);

/**
 * 获取文件属性（FUSE操作）
 */
int sbvfs_getattr(const char *path, struct stat *stbuf, sbvfs_state_t *state);

/**
 * 读取目录（FUSE操作）
 */
int sbvfs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                  off_t offset, struct fuse_file_info *fi, sbvfs_state_t *state);

/**
 * 打开文件（FUSE操作）
 */
int sbvfs_open(const char *path, struct fuse_file_info *fi, sbvfs_state_t *state);

/**
 * 读取文件（FUSE操作）
 */
int sbvfs_read(const char *path, char *buf, size_t size, off_t offset,
               struct fuse_file_info *fi, sbvfs_state_t *state);

/**
 * 写入文件（FUSE操作）
 */
int sbvfs_write(const char *path, const char *buf, size_t size, off_t offset,
                struct fuse_file_info *fi, sbvfs_state_t *state);

/**
 * 创建文件（FUSE操作）
 */
int sbvfs_create(const char *path, mode_t mode, struct fuse_file_info *fi,
                 sbvfs_state_t *state);

/**
 * 删除文件（FUSE操作）
 */
int sbvfs_unlink(const char *path, sbvfs_state_t *state);

/**
 * 重命名文件（FUSE操作）
 */
int sbvfs_rename(const char *oldpath, const char *newpath, sbvfs_state_t *state);

/* ========== 版本管理API ========== */

/**
 * 创建文件版本
 * @param path 文件路径
 * @param state 文件系统状态
 * @return 版本ID，失败返回0
 */
uint64_t sbvfs_create_version(const char *path, sbvfs_state_t *state);

/**
 * 获取文件版本列表
 * @param path 文件路径
 * @param state 文件系统状态
 * @return 版本信息数组，调用者负责释放
 */
file_version_t* sbvfs_list_versions(const char *path, sbvfs_state_t *state, size_t *count);

/**
 * 恢复文件到指定版本
 * @param path 文件路径
 * @param version_id 版本ID
 * @param state 文件系统状态
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_restore_version(const char *path, uint64_t version_id, sbvfs_state_t *state);

/**
 * 删除指定版本
 * @param path 文件路径
 * @param version_id 版本ID
 * @param state 文件系统状态
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_delete_version(const char *path, uint64_t version_id, sbvfs_state_t *state);

/* ========== 存储优化API ========== */

/**
 * 计算数据块哈希值
 * @param data 数据指针
 * @param size 数据大小
 * @param hash 输出哈希值缓冲区（至少65字节）
 */
void sbvfs_calculate_hash(const void *data, size_t size, char *hash);

/**
 * 压缩数据
 * @param data 输入数据
 * @param size 输入数据大小
 * @param compressed 输出压缩数据缓冲区
 * @param compressed_size 输入：缓冲区大小，输出：压缩后大小
 * @param algorithm 压缩算法
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_compress(const void *data, size_t size, void *compressed,
                   size_t *compressed_size, compress_algorithm_t algorithm);

/**
 * 解压数据
 * @param compressed 压缩数据
 * @param compressed_size 压缩数据大小
 * @param data 输出解压数据缓冲区
 * @param data_size 输入：缓冲区大小，输出：解压后大小
 * @param algorithm 压缩算法
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_decompress(const void *compressed, size_t compressed_size,
                     void *data, size_t *data_size, compress_algorithm_t algorithm);

/**
 * 存储数据块（带去重）
 * @param data 数据
 * @param size 数据大小
 * @param hash 输出哈希值缓冲区（至少65字节）
 * @param state 文件系统状态
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_store_block(const void *data, size_t size, char *hash, sbvfs_state_t *state);

/**
 * 检索数据块
 * @param hash 数据块哈希值
 * @param data 输出数据缓冲区
 * @param size 输入：缓冲区大小，输出：数据大小
 * @param state 文件系统状态
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_retrieve_block(const char *hash, void *data, size_t *size, sbvfs_state_t *state);

/* ========== 完整性检查API ========== */

/**
 * 计算文件校验和
 * @param path 文件路径
 * @param hash 输出哈希值缓冲区（至少65字节）
 * @param state 文件系统状态
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_calculate_file_hash(const char *path, char *hash, sbvfs_state_t *state);

/**
 * 验证文件完整性
 * @param path 文件路径
 * @param state 文件系统状态
 * @return 完整返回true，损坏返回false
 */
bool sbvfs_verify_file(const char *path, sbvfs_state_t *state);

/**
 * 验证所有文件完整性
 * @param state 文件系统状态
 * @return 损坏文件数量
 */
size_t sbvfs_verify_all_files(sbvfs_state_t *state);

/* ========== 管理API ========== */

/**
 * 获取文件系统统计信息
 * @param state 文件系统状态
 * @param stats 输出统计信息字符串（JSON格式）
 * @param size 缓冲区大小
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_get_stats(sbvfs_state_t *state, char *stats, size_t size);

/**
 * 清理未使用的数据块
 * @param state 文件系统状态
 * @return 清理的数据块数量
 */
size_t sbvfs_cleanup_blocks(sbvfs_state_t *state);

/**
 * 导出文件系统元数据
 * @param state 文件系统状态
 * @param output_path 输出文件路径
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_export_metadata(sbvfs_state_t *state, const char *output_path);

/**
 * 导入文件系统元数据
 * @param state 文件系统状态
 * @param input_path 输入文件路径
 * @return 成功返回0，失败返回错误码
 */
int sbvfs_import_metadata(sbvfs_state_t *state, const char *input_path);

#endif /* SBVFS_H */