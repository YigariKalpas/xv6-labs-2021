#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"
#include "kernel/fs.h"

// 从包含路径的完整字符串中截取出纯文件
char* fmtname(char *path) {
    char *p;

    // 从后往前查找第一个 '/' 字符
    for (p = path + strlen(path); p >= path && *p != '/'; p--)
        ;
    p++;
    return p; //即为找到的文件首字母位置
}

void find(char *path, char *target) {
    char buf[512], *p;
    int fd;
    struct dirent de;
    struct stat st;

    // 打开路径
    if ((fd = open(path, 0)) < 0) {
        fprintf(2, "find: cannot open %s\n", path);
        return;
    }

    // 获取文件状态
    if (fstat(fd, &st) < 0) {
        fprintf(2, "find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    // 根据类型处理
    switch (st.type) {
    case T_FILE:
        // 如果是文件，比较文件名是否与目标一致
        if (strcmp(fmtname(path), target) == 0) {
            printf("%s\n", path);
        }
        break;

    case T_DIR:
        // 检查路径长度是否超出缓冲区
        if (strlen(path) + 1 + DIRSIZ + 1 > sizeof(buf)) {
            printf("find: path too long\n");
            break;
        }

        // 将当前路径拷贝
        strcpy(buf, path);
        p = buf + strlen(buf);
        *p++ = '/';

        // 读取目录下的每一个 dirent 项
        while (read(fd, &de, sizeof(de)) == sizeof(de)) {
            // inum == 0 表示无效/未使用的目录项
            if (de.inum == 0) {
                continue;
            }

            // 过滤掉 "." 和 ".."，防止递归死循环导致栈溢出
            if (strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0) {
                continue;
            }

            memmove(p, de.name, DIRSIZ);
            p[DIRSIZ] = 0;

            // 递归查找子路径
            find(buf, target);
        }
        break;
    }

    close(fd);
}

int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(2, "Usage: find <path> <target_filename>\n");
        exit(1);
    }

    find(argv[1], argv[2]);
    exit(0);
}
