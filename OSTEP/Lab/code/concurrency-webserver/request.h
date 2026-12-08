#ifndef __REQUEST_H__
#define __REQUEST_H__

#include <sys/types.h>

#define REQ_MAXBUF (8192)

// [added] a parsed request, so parsing (master, for SFF) and serving (worker)
// can happen in different threads
typedef struct {
    int fd;
    int status;                     // 0 = ok, else an HTTP error to send (403/404/501)
    int is_static;
    mode_t mode;
    off_t size;                     // file size: the SFF scheduling key
    char method[REQ_MAXBUF];
    char uri[REQ_MAXBUF];
    char filename[REQ_MAXBUF];
    char cgiargs[REQ_MAXBUF];
} request_t;

void request_handle(int fd);
void request_prepare(int fd, request_t *r);   // [added]
void request_serve(request_t *r);             // [added]

#endif // __REQUEST_H__
