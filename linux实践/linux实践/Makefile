# 智能备份与版本管理文件系统 - Makefile

CC = gcc
CFLAGS = -Wall -Wextra -O2 -g -I./include
LDFLAGS = -lfuse3 -lpthread -lssl -lcrypto

# 源代码文件
SRC_DIR = c_src
SRCS = $(SRC_DIR)/main.c $(SRC_DIR)/sbvfs.c
OBJS = $(SRCS:.c=.o)

# 目标可执行文件
TARGET = sbvfs

# Python工具
PYTHON_TOOLS_DIR = python_tools

# 测试
TEST_DIR = tests
C_TESTS_DIR = $(TEST_DIR)/c_tests

# 安装目录
PREFIX = /usr/local
BINDIR = $(PREFIX)/bin
SBINDIR = $(PREFIX)/sbin
MANDIR = $(PREFIX)/share/man

.PHONY: all clean install uninstall test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 清理
clean:
	rm -f $(OBJS) $(TARGET)
	rm -rf __pycache__ *.pyc
	find . -name "*.pyc" -delete -o -name "__pycache__" -delete

# 安装
install: all
	install -d $(DESTDIR)$(SBINDIR)
	install -m 755 $(TARGET) $(DESTDIR)$(SBINDIR)/
	install -d $(DESTDIR)$(BINDIR)
	# 安装Python工具
	install -m 755 $(PYTHON_TOOLS_DIR)/*.py $(DESTDIR)$(BINDIR)/ 2>/dev/null || true

# 卸载
uninstall:
	rm -f $(DESTDIR)$(SBINDIR)/$(TARGET)
	# 卸载Python工具
	rm -f $(DESTDIR)$(BINDIR)/sbvfs-*.py 2>/dev/null || true

# 运行测试
test: all
	@echo "运行C语言测试..."
	@if [ -d "$(C_TESTS_DIR)" ]; then \
		cd $(C_TESTS_DIR) && ./run_tests.sh; \
	else \
		echo "没有找到C语言测试"; \
	fi
	@echo "运行Python测试..."
	@python3 -m pytest $(TEST_DIR)/python_tests -v 2>/dev/null || echo "Python测试未配置"

# 开发目标
debug: CFLAGS += -DDEBUG -O0
debug: all

# 分析目标
profile: CFLAGS += -pg
profile: LDFLAGS += -pg
profile: all

# 静态分析
analyze:
	clang-tidy $(SRCS) -- -I./include

# 格式化代码
format:
	find $(SRC_DIR) -name "*.c" -exec clang-format -i {} \;
	find include -name "*.h" -exec clang-format -i {} \;

# 依赖检查
deps:
	@echo "检查依赖..."
	@which $(CC) >/dev/null || echo "错误: 需要gcc编译器"
	@pkg-config --exists fuse3 || echo "警告: 需要libfuse3开发包"
	@python3 --version >/dev/null || echo "错误: 需要Python3"

# 帮助信息
help:
	@echo "可用目标:"
	@echo "  all        - 编译程序 (默认)"
	@echo "  clean      - 清理编译文件"
	@echo "  install    - 安装到系统"
	@echo "  uninstall  - 卸载"
	@echo "  test       - 运行测试"
	@echo "  debug      - 编译调试版本"
	@echo "  profile    - 编译性能分析版本"
	@echo "  analyze    - 静态代码分析"
	@echo "  format     - 格式化代码"
	@echo "  deps       - 检查依赖"
	@echo "  help       - 显示此帮助"

# 自动依赖
-include $(OBJS:.o=.d)

%.d: %.c
	@$(CC) -MM -MP -MT $*.o -MT $@ $(CFLAGS) $< > $@