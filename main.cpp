#include <asm-generic/errno-base.h>
#include <asm-generic/errno.h>
#include <asm-generic/socket.h>
#include <cstddef>
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include<errno.h>
#include"http_conn.h"
#include"threadpool.h"
#include"log.h"
#include"timer_heap.h"
#define MAX_FD 655535
#define MAX_EVENT_NUMBER 10000
#define TIMESLOT 30

// 将文件描述符设置为非阻塞模式
void setnonblocking(int fd)
{
    int old_option=fcntl(fd,F_GETFL);
    int new_option=old_option|O_NONBLOCK;
    fcntl(fd, F_SETFL, new_option);
}
int main(int argc,char *argv[]) {
    Log::get_instance()->init("ServerLog", 2000, 800000, 8); // 队列大小大于 0 时启用异步日志
    LOG_INFO("========== Server Start ==========");
    if(argc<=1)
    {
        LOG_ERROR("usage:%s port_number",argv[0]);
        return 1;
    }
    int port=atoi(argv[1]);
    threadpool<http_conn>*pool=new threadpool<http_conn>();
    http_conn *users=new http_conn[MAX_FD];
    timer_heap timers(TIMESLOT);
    // 创建监听套接字
    int listenfd = socket(AF_INET, SOCK_STREAM, 0);

    // 开启端口复用，避免服务器重启时出现 Address already in use
    int reuse=1;
    setsockopt(listenfd,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));

    struct sockaddr_in address;
    bzero(&address, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY); // 监听本机所有网卡地址
    address.sin_port = htons(port);

    int ret=bind(listenfd, (struct sockaddr*)&address, sizeof(address));
    if(ret==-1)
    {
        perror("bind error");
    }
    listen(listenfd, 5);

    // 创建 epoll 实例，内核中使用红黑树维护被监听的文件描述符
    int epollfd = epoll_create(5);
    epoll_event events[MAX_EVENT_NUMBER]; // 就绪事件数组
    http_conn::m_epollfd=epollfd;
    epoll_event tep;
    tep.events=EPOLLIN|EPOLLET;
    setnonblocking(listenfd);
    tep.data.fd=listenfd;
    // 将监听套接字加入 epoll
    epoll_ctl(http_conn::m_epollfd,EPOLL_CTL_ADD,listenfd,&tep);


    while(true) {
        int timeout = timers.get_next_timeout(users);
        int number = epoll_wait(epollfd, events, 1024, timeout); // 返回就绪事件数量，超时后清理空闲连接
        if (number < 0 && errno != EINTR) {
            LOG_ERROR("epoll_wait error: %s", strerror(errno));
            break;
        }
        for(int i = 0; i < number; i++) {
            int sockfd = events[i].data.fd;
            
            if(sockfd == listenfd) { // 监听套接字可读，说明有新的客户端连接到达
                while(true)
                {
                struct sockaddr_in client_addr;
                socklen_t client_addr_len;
                client_addr_len=sizeof(client_addr);
                int cfd=accept(listenfd,(struct sockaddr*)&client_addr,&client_addr_len); // 接收客户端连接
                if(cfd<0) // accept 失败或当前无更多连接可接收
                {
                    if(errno==EAGAIN||errno==EWOULDBLOCK)
                    {break;}
                    break;
                }
                if(http_conn::m_user_count>=MAX_FD) // 连接数达到上限
                {
                    close(cfd);
                    break;
                }
                else{
                    // 初始化新连接并注册到 epoll
                    users[cfd].init(cfd);
                    users[cfd].refresh_timer();
                    timers.add_timer(cfd, users[cfd].get_timer_version());
                }
                }
            } 
            else if(events[i].events&(EPOLLRDHUP|EPOLLHUP|EPOLLERR))
            {
                users[sockfd].close_conn();
            }
            else if(events[i].events & EPOLLIN) {
                users[sockfd].refresh_timer();
                timers.add_timer(sockfd, users[sockfd].get_timer_version());
                LOG_ACCESS("Main: Task appended for fd %d\n", sockfd);
                if (!pool->append(users + sockfd)) {
                    users[sockfd].close_conn();
                }
                    }
            else if(events[i].events&EPOLLOUT){
                users[sockfd].refresh_timer();
                timers.add_timer(sockfd, users[sockfd].get_timer_version());
                if(!users[sockfd].write()){
                    users[sockfd].close_conn();
                }
            }

                }
        timers.tick(users);
            }
    delete[]users;
    delete pool;
    close(listenfd);
    return 0;
}
