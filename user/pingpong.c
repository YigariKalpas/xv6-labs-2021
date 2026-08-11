#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc,char *argv[]){
	if(argc >= 2){
		fprintf(2,"Error command of ping-pong.\n");
		exit(1);
	}
	int p1[2];
	int p2[2];
	char buf[1];
	//创建管道
	if(pipe(p1) < 0 || pipe(p2) < 0){
		fprintf(2,"pingpong: pipe failed\n");
		exit(1);
	}
	
	int pid = fork();
	if(pid < 0){
		fprintf(2,"pingpong: fork failed\n");
		exit(1);
	}
	//子进程
	if(pid == 0){
		close(p1[1]) ;//管道p1写端禁止
		close(p2[0]) ;

		if(read(p1[0],buf,1) != 1){
			fprintf(2,"pingpang:child read error\n");
			exit(1);
		}
		printf("%d: received ping\n",getpid()) ;

		if(write(p2[1],buf,1) != 1){
			fprintf(2,"pingpong: child write error\n");
			exit(1);
		}
		close(p1[0]);
		close(p2[1]);
		exit(0);
	} else{
		// --- 父进程分支 ---
	        close(p1[0]); // 关闭 p1 读端
	        close(p2[1]); // 关闭 p2 写端

	        // 发送 1 字节给子进程
	        if (write(p1[1], "a", 1) != 1) {
        	    fprintf(2, "parent write error\n");
        	    exit(1);
       		}

       		// 阻塞等待读取子进程的响应
      		if (read(p2[0], buf, 1) != 1) {
            		fprintf(2, "parent read error\n");
            		exit(1);
        	}
       		printf("%d: received pong\n", getpid());

        	close(p1[1]);
        	close(p2[0]);
        	wait(0); // 等待子进程结束
        	exit(0);
	}
	exit(0);
}
