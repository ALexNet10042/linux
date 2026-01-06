/**
 * 智能备份与版本管理文件系统 - C语言主程序
 *
 * 基于libfuse实现的透明版本管理文件系统
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fuse.h>
#include <unistd.h>
#include <signal.h>

#include "../include/sbvfs.h"

/* 文件系统全局状态 */
static sbvfs_state_t *g_state = NULL;

/* 信号处理 */
static volatile sig_atomic_t g_should_exit = 0;

static void signal_handler(int sig) {
    (void)sig;
    g_should_exit = 1;
}

/* ========== FUSE操作实现 ========== */

static int sbvfs_fuse_getattr(const char *path, struct stat *stbuf) {
    memset(stbuf, 0, sizeof(struct stat));

    if (strcmp(path, "/") == 0) {
        // 根目录
        stbuf->st_mode = S_IFDIR | 0755;
        stbuf->st_nlink = 2;
        return 0;
    }

    // 调用核心API
    return sbvfs_getattr(path, stbuf, g_state);
}

static int sbvfs_fuse_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
                             off_t offset, struct fuse_file_info *fi) {
    (void)offset;
    (void)fi;

    if (strcmp(path, "/") != 0) {
        return -ENOENT;
    }

    filler(buf, ".", NULL, 0);
    filler(buf, "..", NULL, 0);
    filler(buf, "test.txt", NULL, 0);
    filler(buf, "documents", NULL, 0);

    return 0;
}

static int sbvfs_fuse_open(const char *path, struct fuse_file_info *fi) {
    return sbvfs_open(path, fi, g_state);
}

static int sbvfs_fuse_read(const char *path, char *buf, size_t size, off_t offset,
                          struct fuse_file_info *fi) {
    return sbvfs_read(path, buf, size, offset, fi, g_state);
}

static int sbvfs_fuse_write(const char *path, const char *buf, size_t size,
                           off_t offset, struct fuse_file_info *fi) {
    return sbvfs_write(path, buf, size, offset, fi, g_state);
}

static int sbvfs_fuse_create(const char *path, mode_t mode,
                            struct fuse_file_info *fi) {
    return sbvfs_create(path, mode, fi, g_state);
}

static int sbvfs_fuse_unlink(const char *path) {
    return sbvfs_unlink(path, g_state);
}

static int sbvfs_fuse_rename(const char *oldpath, const char *newpath) {
    return sbvfs_rename(oldpath, newpath, g_state);
}

static int sbvfs_fuse_mkdir(const char *path, mode_t mode) {
    (void)path;
    (void)mode;
    // TODO: 实现mkdir
    return 0;
}

static int sbvfs_fuse_rmdir(const char *path) {
    (void)path;
    // TODO: 实现rmdir
    return 0;
}

static int sbvfs_fuse_truncate(const char *path, off_t size) {
    (void)path;
    (void)size;
    // TODO: 实现truncate
    return 0;
}

static int sbvfs_fuse_utimens(const char *path, const struct timespec ts[2]) {
    (void)path;
    (void)ts;
    // TODO: 实现utimens
    return 0;
}

/* FUSE操作结构体 */
static struct fuse_operations sbvfs_oper = {
    .getattr    = sbvfs_fuse_getattr,
    .readdir    = sbvfs_fuse_readdir,
    .open       = sbvfs_fuse_open,
    .read       = sbvfs_fuse_read,
    .write      = sbvfs_fuse_write,
    .create     = sbvfs_fuse_create,
    .unlink     = sbvfs_fuse_unlink,
    .rename     = sbvfs_fuse_rename,
    .mkdir      = sbvfs_fuse_mkdir,
    .rmdir      = sbvfs_fuse_rmdir,
    .truncate   = sbvfs_fuse_truncate,
    .utimens    = sbvfs_fuse_utimens,
};

/* ========== 辅助函数 ========== */

static void print_usage(const char *progname) {
    fprintf(stderr,
        "智能备份与版本管理文件系统 v1.0\n"
        "用法: %s [选项] 挂载点\n"
        "\n"
        "选项:\n"
        "  -c, --config FILE    配置文件路径 (默认: sbvfs.conf)\n"
        "  -d, --debug          启用调试模式\n"
        "  -f, --foreground     在前台运行\n"
        "  -h, --help           显示此帮助信息\n"
        "\n"
        "示例:\n"
        "  %s /mnt/sbvfs -c myconfig.conf\n"
        "  %s /mnt/backup -d -f\n",
        progname, progname, progname);
}

static int parse_arguments(int argc, char *argv[], struct fuse_args *out_args,
                          char **config_path) {
    struct fuse_args args = FUSE_ARGS_INIT(argc, argv);
    int ret = 0;

    // 默认配置
    *config_path = strdup("sbvfs.conf");

    // 解析选项
    for (int i = 1; i < args.argc; i++) {
        if (strcmp(args.argv[i], "-h") == 0 || strcmp(args.argv[i], "--help") == 0) {
            print_usage(argv[0]);
            ret = 1;
            break;
        } else if (strcmp(args.argv[i], "-c") == 0 || strcmp(args.argv[i], "--config") == 0) {
            if (i + 1 < args.argc) {
                free(*config_path);
                *config_path = strdup(args.argv[++i]);
            } else {
                fprintf(stderr, "错误: -c 选项需要参数\n");
                ret = -1;
                break;
            }
        } else if (strcmp(args.argv[i], "-d") == 0 || strcmp(args.argv[i], "--debug") == 0) {
            // 已包含在FUSE参数中
        } else if (strcmp(args.argv[i], "-f") == 0 || strcmp(args.argv[i], "--foreground") == 0) {
            // 已包含在FUSE参数中
        }
    }

    if (ret == 0) {
        *out_args = args;
    } else {
        fuse_opt_free_args(&args);
    }

    return ret;
}

/* ========== 主函数 ========== */

int main(int argc, char *argv[]) {
    struct fuse_args args;
    char *config_path = NULL;
    int ret = 0;

    // 解析命令行参数
    int parse_result = parse_arguments(argc, argv, &args, &config_path);
    if (parse_result != 0) {
        free(config_path);
        return parse_result > 0 ? 0 : 1;
    }

    // 初始化文件系统
    printf("初始化智能备份文件系统...\n");
    printf("配置文件: %s\n", config_path);

    g_state = sbvfs_init(config_path);
    if (!g_state) {
        fprintf(stderr, "错误: 无法初始化文件系统\n");
        free(config_path);
        fuse_opt_free_args(&args);
        return 1;
    }

    free(config_path);

    // 设置信号处理
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("文件系统初始化完成\n");
    printf("开始挂载...\n");

    // 运行FUSE主循环
    ret = fuse_main(args.argc, args.argv, &sbvfs_oper, NULL);

    // 清理
    printf("卸载文件系统...\n");
    sbvfs_destroy(g_state);
    fuse_opt_free_args(&args);

    return ret;
}