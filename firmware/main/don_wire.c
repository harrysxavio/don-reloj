#include "don_wire.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#ifdef ESP_PLATFORM
#include "lwip/sockets.h"
#include "lwip/inet.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>
#endif

static int64_t now_ms(void)
{
    struct timespec t={0};
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static int ready(int fd,bool write,int64_t deadline,don_wire_cancel_t stop)
{
    while(!stop||!stop()) {
        int64_t remaining=deadline-now_ms();
        if(remaining<=0) return DON_WIRE_TIMEOUT;
        const long slice=(long)(remaining>160?160:remaining);
        struct timeval wait={.tv_sec=0,.tv_usec=slice*1000};
        fd_set f;
        FD_ZERO(&f);FD_SET(fd,&f);
        int count=select(fd+1,write?NULL:&f,write?&f:NULL,NULL,&wait);
        if(count>0)return 0;
        if(count<0&&errno!=EINTR)return DON_WIRE_CLOSED;
    }
    return DON_WIRE_CANCEL;
}
static bool transient_errno(void)
{
    return errno==EINTR||errno==EWOULDBLOCK||errno==EAGAIN;
}
static int put_bytes(int fd,const void *message,size_t length,int64_t end,don_wire_cancel_t stop)
{
    const char *p=message;
    while(length) {
        int r=ready(fd,true,end,stop);
        if(r)return r;
#ifdef MSG_NOSIGNAL
        ssize_t sent=send(fd,p,length,MSG_NOSIGNAL);
#else
        ssize_t sent=send(fd,p,length,0);
#endif
        if(sent>0) {p+=sent;length-=(size_t)sent;}
        else if(sent<0&&(transient_errno()||errno==ENOBUFS||errno==ENOMEM)) {
            // lwIP can report writable before it can allocate another TCP segment.
#ifdef ESP_PLATFORM
            vTaskDelay(pdMS_TO_TICKS(12)+1);
#else
            const struct timespec pause={.tv_sec=0,.tv_nsec=12000000};
            nanosleep(&pause,NULL);
#endif
        } else return DON_WIRE_CLOSED;
    }
    return 0;
}
static int read_packet(int fd,char *buffer,size_t cap,int64_t end,don_wire_cancel_t stop)
{
    for(;;) {
        int r=ready(fd,false,end,stop);
        if(r)return r;
        ssize_t result=recv(fd,buffer,cap,0);
        if(result>0)return (int)result;
        if(result==0||!transient_errno())return DON_WIRE_CLOSED;
    }
}
static int response(int fd,char *out,size_t cap,int64_t end,don_wire_cancel_t stop)
{
    char header[1536];
    size_t used=0;
    char *body=NULL;
    while(!body) {
        if(used+1>=sizeof(header))return DON_WIRE_INVALID;
        int n=read_packet(fd,header+used,sizeof(header)-1-used,end,stop);
        if(n<=0)return n;
        used+=(size_t)n;
        header[used]=0;
        body=strstr(header,"\r\n\r\n");
    }
    char *limit=body;
    body+=4;
    if((limit-header)<12||strncmp(header,"HTTP/1.",7)||header[8]!=' '||
       !isdigit((unsigned char)header[9])||!isdigit((unsigned char)header[10])||!isdigit((unsigned char)header[11]))return DON_WIRE_INVALID;
    int code=(header[9]-'0')*100+(header[10]-'0')*10+header[11]-'0';
    long declared=-1;
    char *line=strstr(header,"\r\n");
    while(line&&line<limit) {
        line+=2;
        if(!strncasecmp(line,"Content-Length:",15)) {
            if(declared!=-1)return DON_WIRE_INVALID;
            char *begin=line+15;
            while(*begin==' '||*begin=='\t')begin++;
            if(!isdigit((unsigned char)*begin))return DON_WIRE_INVALID;
            char *endptr;
            declared=strtol(begin,&endptr,10);
            while(*endptr==' '||*endptr=='\t')endptr++;
            if(*endptr!='\r'||declared<0||(unsigned long)declared>=cap)return DON_WIRE_INVALID;
        }
        if(!strncasecmp(line,"Transfer-Encoding:",18))return DON_WIRE_INVALID;
        line=strstr(line,"\r\n");
    }
    if(declared<0)return DON_WIRE_INVALID;
    size_t prefix=used-(size_t)(body-header);
    if(prefix>(size_t)declared)return DON_WIRE_INVALID;
    memcpy(out,body,prefix);
    while(prefix<(size_t)declared) {
        int n=read_packet(fd,out+prefix,(size_t)declared-prefix,end,stop);
        if(n<=0){out[0]=0;return n;}
        prefix+=(size_t)n;
    }
    out[prefix]=0;
    return code;
}

int don_wire_exchange(uint32_t address,uint16_t port,bool post,const char *path,
                      const char *token,const void *data,size_t data_size,
                      char *out,size_t capacity,int timeout,don_wire_cancel_t cancelled)
{
    if(!out||!capacity||!path||path[0]!='/'||strpbrk(path," \r\n\t")||
       !token||strlen(token)!=48||strspn(token,"0123456789abcdef")!=48||
       (data_size>0&&(!data||!post))||data_size>640044||timeout<1)return DON_WIRE_INVALID;
    out[0]=0;
    if(cancelled&&cancelled())return DON_WIRE_CANCEL;
    struct sockaddr_in peer={0};
    peer.sin_family=AF_INET;peer.sin_port=htons(port);peer.sin_addr.s_addr=address;
    char ip[INET_ADDRSTRLEN],header[365],content[80]="";
    if(!inet_ntop(AF_INET,&peer.sin_addr,ip,sizeof(ip)))return DON_WIRE_INVALID;
    if(post)snprintf(content,sizeof(content),"%sContent-Length: %zu\r\n",
                     data_size?"Content-Type: audio/wav\r\n":"",data_size);
    int length=snprintf(header,sizeof(header),"%s %s HTTP/1.1\r\nHost: %s:%u\r\n"
                        "Connection: close\r\nAccept: application/json\r\nX-Don-Token: %s\r\n%s\r\n",
                        post?"POST":"GET",path,ip,port,token,content);
    if(length<1||(size_t)length>=sizeof(header))return DON_WIRE_INVALID;
    int fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(fd<0)return DON_WIRE_CONNECT;
    const int64_t end=now_ms()+timeout;
    int status=DON_WIRE_CONNECT;
    int flags=fcntl(fd,F_GETFL,0);
    if(flags<0||fcntl(fd,F_SETFL,flags|O_NONBLOCK)<0)goto done;
    if(connect(fd,(struct sockaddr *)&peer,sizeof(peer))<0) {
        if(errno!=EINPROGRESS&&errno!=EALREADY&&!transient_errno())goto done;
        status=ready(fd,true,end,cancelled);
        if(status)goto done;
        int error=0;
        socklen_t sz=sizeof(error);
        if(getsockopt(fd,SOL_SOCKET,SO_ERROR,&error,&sz)<0||error) {status=DON_WIRE_CONNECT;goto done;}
    }
    if(data_size) {
        // Keep each write below one TCP segment and stage from the PSRAM
        // recording into the worker's internal stack. Include audio in the
        // first block rather than sending an empty request body after its headers.
        unsigned char block[1024];
        const unsigned char *audio=data;
        size_t offset=0;
        size_t room=sizeof(block)-(size_t)length;
        size_t piece=data_size<room?data_size:room;
        memcpy(block,header,(size_t)length);
        memcpy(block+length,audio,piece);
        status=put_bytes(fd,block,(size_t)length+piece,end,cancelled);
        if(!status)offset=piece;
        while(!status&&offset<data_size) {
            size_t remaining=data_size-offset;
            piece=remaining<sizeof(block)?remaining:sizeof(block);
            memcpy(block,audio+offset,piece);
            status=put_bytes(fd,block,piece,end,cancelled);
            if(!status)offset+=piece;
        }
        // A failed body write is not an uncertain acknowledgement. Do
        // not start status polling for a job that was never delivered.
        if(status&&status!=DON_WIRE_CANCEL)status=DON_WIRE_UPLOAD;
    } else {
        status=put_bytes(fd,header,(size_t)length,end,cancelled);
    }
    if(!status)status=response(fd,out,capacity,end,cancelled);
done:
    close(fd);
    return status;
}
