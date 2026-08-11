#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

// 递归素数筛函数：输入为当前进程用于读取数据的管道读端 fd
void sieve(int left_fd) {
    int p;
    // 1. 读取第一个数，若读不到（EOF），说明上游数据已流尽，直接退出
    if (read(left_fd, &p, sizeof(int)) == 0) {
        close(left_fd);
        exit(0);
    }

    // 2. 读到的第一个数必为素数
    printf("prime %d\n", p);

    // 3. 创建发往下一个进程的管道
    int right_fd[2];
    if (pipe(right_fd) < 0) {
        fprintf(2, "primes: pipe failed\n");
        exit(1);
    }

    // 4. 创建下一个子进程
    int pid = fork();
    if (pid < 0) {
        fprintf(2, "primes: fork failed\n");
        exit(1);
    }

    if (pid == 0) {
        // --- 子进程路径 (作为下一个链表节点) ---
        close(right_fd[1]); // 子进程只读 right_fd[0]，关闭写端
        close(left_fd);     // 子进程不再需要祖父进程的管道读端，极关键！防止 FD 泄漏

        // 递归进入下一级筛选
        sieve(right_fd[0]);
    } else {
        // --- 父进程路径 (当前筛节点) ---
        close(right_fd[0]); // 父进程只写 right_fd[1]，关闭读端

        int n;
        // 持续从左侧管道读取剩余的数
        while (read(left_fd, &n, sizeof(int)) > 0) {
            // 如果不能被当前素数 p 整除，则传给右侧子进程
            if (n % p != 0) {
                write(right_fd[1], &n, sizeof(int));
            }
        }

        // 5. 传输完毕，清理资源并等待子进程结束
        close(left_fd);
        close(right_fd[1]); // 关闭右写端，触发子进程 read 收到 EOF 退出
        wait(0);            // 等待右侧链表全部退出，避免僵尸进程
        exit(0);
    }
}

int main(int argc, char *argv[]) {
    int p[2];
    if (pipe(p) < 0) {
        fprintf(2, "primes: initial pipe failed\n");
        exit(1);
    }

    if (fork() == 0) {
        // 子进程进入筛链条
        close(p[1]);
        sieve(p[0]);
    } else {
        // 主进程：产生 2 到 35 的数字流
        close(p[0]);
        for (int i = 2; i <= 35; i++) {
            write(p[1], &i, sizeof(int));
        }
        close(p[1]); // 关掉写端，发送 EOF
        wait(0);     // 等待所有子进程链条执行完毕
        exit(0);
    }

    return 0;
}
