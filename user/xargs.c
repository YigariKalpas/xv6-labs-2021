#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/param.h" 

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(2, "Usage: xargs <command> [args...]\n");
        exit(1);
    }

    char *child_argv[MAXARG];

    // 将 xargs 自身的固定参数复制到子进程参数列表中
    // 例如：xargs echo bye -> child_argv[0] = "echo", child_argv[1] = "bye"
    for (int i = 1; i < argc; i++) {
        child_argv[i - 1] = argv[i];
    }

    char buf[512];
    int n;

    // 循环逐行读取标准输入 (fd 0)
    while (1) {
        int buf_idx = 0;
        int arg_count = argc - 1; // 当前子参数数组的起始插入位置

        // 逐字符读取一行，直到遇到 '\n' 或 EOF
        while ((n = read(0, &buf[buf_idx], 1)) > 0) {
            if (buf[buf_idx] == '\n') {
                buf[buf_idx] = '\0';
                break;
            }
            buf_idx++;
        }

        // 如果既没读到数据也到了 EOF，说明输入结束，退出主循环
        if (n <= 0 && buf_idx == 0) {
            break;
        }

        // 解析当前行中的空格/制表符，切分出具体的参数
        int p = 0;
        while (p < buf_idx) {
            // 跳过前导空格和制表符
            while (p < buf_idx && (buf[p] == ' ' || buf[p] == '\t')) {
                buf[p] = '\0';
                p++;
            }
            if (p >= buf_idx) break;

            // 记录当前参数的内存起始指针
            child_argv[arg_count++] = &buf[p];

            // 找到当前参数的结尾，并将空格替换为字符串结束符 '\0'
            while (p < buf_idx && buf[p] != ' ' && buf[p] != '\t') {
                p++;
            }
            if (p < buf_idx) {
                buf[p] = '\0';
                p++;
            }
        }

        child_argv[arg_count] = 0;

        // 创建子进程并调用 exec 执行目标命令
        if (fork() == 0) {
            exec(child_argv[0], child_argv);
            // 如果 exec 返回，说明找不到命令或执行失败
            fprintf(2, "xargs: exec %s failed\n", child_argv[0]);
            exit(1);
        } else {
            // 父进程必须阻塞等待子进程执行完，才能安全重用 buf 缓冲区读取下一行
            wait(0);
        }
    }

    exit(0);
}
