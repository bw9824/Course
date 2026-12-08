# Lab 8 – Concurrent Web Server

> **Context.** OSTEP project `concurrency-webserver`: turn the provided single-threaded HTTP server into a **multi-threaded** one: a master thread, a fixed pool of workers, a bounded buffer of connections, and two **scheduling policies** (FIFO and Smallest File First), plus basic path security. Topics: producer/consumer with condition variables (CH30), scheduling (CH07). Changed files: `wserver.c`, `request.c`, `request.h`, `Makefile`. Every change is marked `[added]` or `[changed]`, and the starter code and comments are kept. Sources: `Lab/code/concurrency-webserver/` (the modified Makefile is saved as `wserver.mk`; rename it back to `Makefile` in the project).

![OSTEP_LAB_webserver|800](../Picture/OSTEP_LAB_webserver.png)

---

## 1. The assignment (the "question")

### 1.1 Rules
| Item | Requirement |
|---|---|
| Usage | `./wserver [-d basedir] [-p port] [-t threads] [-b buffers] [-s FIFO\|SFF]`. Defaults: `.`, 10000, 1, 1, FIFO |
| Pool | The master creates `-t` workers at start-up, then only `accept()`s and puts connections into a buffer of `-b` slots |
| Sync | Master **blocks when the buffer is full**; workers **block when it is empty** |
| FIFO | Worker takes the oldest request (in FIFO mode the master must not read from the connection) |
| SFF | Worker takes the request for the **smallest file**, so the master must read the request and `stat()` the file first |
| Security | Requests must stay inside `basedir` (rejecting `..` is acceptable) |

---

## 2. Design

### 2.1 Bounded buffer
- `pthread_mutex_t lock` + 2 condition variables (`not_full`, `not_empty`), with `while` loops around the waits (Mesa semantics).
- **FIFO**: circular array (`head`, `count`).
- **SFF**: unordered array. `get()` scans for the minimum `size` (O(B); B is small) and fills the hole with the last element.

### 2.2 Splitting parsing from serving
For SFF the master needs the file size **before** scheduling, so `request_handle()` was split:

| Function | Who calls it | Does |
|---|---|---|
| `request_prepare(fd, r)` | master (SFF) / worker (FIFO) | Read the request line + headers, parse the URI, reject `..`, `stat()` → fills `request_t` (status, mode, **size**) |
| `request_serve(r)` | worker | Send the error, the static file (`mmap` + `write`), or run the CGI |
| `request_handle(fd)` | (original API) | prepare + serve: same behaviour as before |

### 2.3 Two bugs in the starter code (fixed)
| Bug | Why it matters with threads | Fix |
|---|---|---|
| CGI parent calls `wait(NULL)` | With several workers each running a CGI, `wait()` can reap **another thread's** child. One worker then blocks forever and the other one never reaps its own | Keep the pid from `fork_or_die()` and use `waitpid(pid, …)` |
| `wclient.c`: `sprintf(buf, "%s…", buf)` | Overlapping source/destination is undefined behaviour. With `-O` (fortified `sprintf`) the request is corrupted and `wclient` aborts | Build `wclient` unoptimised as in the original Makefile (the server uses `-O -pthread`) |

### 2.4 `wserver.c`
`code/concurrency-webserver/wserver.c`
```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "request.h"
#include "io_helper.h"

char default_root[] = ".";

// [added] ---------------------------------------------------------------
// Master/worker thread pool with a bounded buffer of connections.
//   FIFO: the master only accept()s and enqueues the fd; a worker parses and
//         serves the oldest request.
//   SFF : the master also parses the request and stat()s the file
//         (request_prepare) so it knows the size; a worker always takes the
//         SMALLEST pending request.
// The buffer is a classic producer/consumer: master waits while it is full,
// workers wait while it is empty (two condition variables).
// ----------------------------------------------------------------------
enum { FIFO, SFF };

static request_t **buffer;        // pending requests (B slots)
static int nbuf;                  // capacity  (-b)
static int count = 0;             // number of pending requests
static int head = 0;              // FIFO: index of the oldest request
static int policy = FIFO;         // (-s)
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t not_full  = PTHREAD_COND_INITIALIZER;
static pthread_cond_t not_empty = PTHREAD_COND_INITIALIZER;

static void put(request_t *r) {
    pthread_mutex_lock(&lock);
    while (count == nbuf)                       // buffer full: master blocks
	pthread_cond_wait(&not_full, &lock);
    if (policy == FIFO) {
	buffer[(head + count) % nbuf] = r;
    } else {
	buffer[count] = r;                      // SFF: unordered, search on get
    }
    count++;
    pthread_cond_signal(&not_empty);
    pthread_mutex_unlock(&lock);
}

static request_t *get(void) {
    pthread_mutex_lock(&lock);
    while (count == 0)                          // buffer empty: worker blocks
	pthread_cond_wait(&not_empty, &lock);
    request_t *r;
    if (policy == FIFO) {
	r = buffer[head];
	head = (head + 1) % nbuf;
    } else {
	int best = 0;                           // smallest file first
	for (int i = 1; i < count; i++)
	    if (buffer[i]->size < buffer[best]->size)
		best = i;
	r = buffer[best];
	buffer[best] = buffer[count - 1];       // fill the hole with the last one
    }
    count--;
    pthread_cond_signal(&not_full);
    pthread_mutex_unlock(&lock);
    return r;
}

static void *worker(void *arg) {
    (void) arg;
    while (1) {
	request_t *r = get();
	if (policy == FIFO)
	    request_prepare(r->fd, r);          // FIFO: the worker parses the request
	request_serve(r);                       // (SFF: already parsed by the master)
	printf("served %s (%ld bytes)\n", r->uri, (long) r->size);
	fflush(stdout);
	close_or_die(r->fd);
	free(r);
    }
    return NULL;
}

//
// ./wserver [-d <basedir>] [-p <portnum>] 
// [added] [-t threads] [-b buffers] [-s FIFO|SFF]
// 
int main(int argc, char *argv[]) {
    int c;
    char *root_dir = default_root;
    int port = 10000;
    int threads = 1;                            // [added] defaults from the spec
    nbuf = 1;
    
    while ((c = getopt(argc, argv, "d:p:t:b:s:")) != -1)
	switch (c) {
	case 'd':
	    root_dir = optarg;
	    break;
	case 'p':
	    port = atoi(optarg);
	    break;
	case 't':                               // [added]
	    threads = atoi(optarg);
	    break;
	case 'b':                               // [added]
	    nbuf = atoi(optarg);
	    break;
	case 's':                               // [added]
	    if (strcmp(optarg, "FIFO") == 0) policy = FIFO;
	    else if (strcmp(optarg, "SFF") == 0) policy = SFF;
	    else { fprintf(stderr, "schedalg must be FIFO or SFF\n"); exit(1); }
	    break;
	default:
	    fprintf(stderr, "usage: wserver [-d basedir] [-p port] [-t threads] [-b buffers] [-s schedalg]\n");
	    exit(1);
	}
    if (threads < 1 || nbuf < 1) {              // [added] must be positive
	fprintf(stderr, "threads and buffers must be positive integers\n");
	exit(1);
    }

    // run out of this directory
    chdir_or_die(root_dir);

    // [added] create the buffer and the worker pool
    buffer = calloc(nbuf, sizeof(request_t *));
    if (buffer == NULL) { perror("calloc"); exit(1); }
    for (int i = 0; i < threads; i++) {
	pthread_t t;
	pthread_create(&t, NULL, worker, NULL);
	pthread_detach(t);
    }

    // now, get to work
    int listen_fd = open_listen_fd_or_die(port);
    while (1) {
	struct sockaddr_in client_addr;
	int client_len = sizeof(client_addr);
	int conn_fd = accept_or_die(listen_fd, (sockaddr_t *) &client_addr, (socklen_t *) &client_len);
	// [changed] instead of handling the request here, hand it to the pool
	request_t *r = malloc(sizeof(request_t));
	if (r == NULL) { perror("malloc"); exit(1); }
	r->fd = conn_fd;
	r->size = 0;
	if (policy == SFF)
	    request_prepare(conn_fd, r);        // master reads + stat()s for SFF
	put(r);
    }
    return 0;
}


    


 
```

### 2.5 `request.c` / `request.h` changes
`code/concurrency-webserver/request.h`
```c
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
```
`code/concurrency-webserver/request.c`
```c
#include "io_helper.h"
#include "request.h"

//
// Some of this code stolen from Bryant/O'Halloran
// Hopefully this is not a problem ... :)
//

#define MAXBUF (8192)

void request_error(int fd, char *cause, char *errnum, char *shortmsg, char *longmsg) {
    char buf[MAXBUF], body[MAXBUF];
    
    // Create the body of error message first (have to know its length for header)
    sprintf(body, ""
	    "<!doctype html>\r\n"
	    "<head>\r\n"
	    "  <title>OSTEP WebServer Error</title>\r\n"
	    "</head>\r\n"
	    "<body>\r\n"
	    "  <h2>%s: %s</h2>\r\n" 
	    "  <p>%s: %s</p>\r\n"
	    "</body>\r\n"
	    "</html>\r\n", errnum, shortmsg, longmsg, cause);
    
    // Write out the header information for this response
    sprintf(buf, "HTTP/1.0 %s %s\r\n", errnum, shortmsg);
    write_or_die(fd, buf, strlen(buf));
    
    sprintf(buf, "Content-Type: text/html\r\n");
    write_or_die(fd, buf, strlen(buf));
    
    sprintf(buf, "Content-Length: %lu\r\n\r\n", strlen(body));
    write_or_die(fd, buf, strlen(buf));
    
    // Write out the body last
    write_or_die(fd, body, strlen(body));
}

//
// Reads and discards everything up to an empty text line
//
void request_read_headers(int fd) {
    char buf[MAXBUF];
    
    readline_or_die(fd, buf, MAXBUF);
    while (strcmp(buf, "\r\n")) {
	readline_or_die(fd, buf, MAXBUF);
    }
    return;
}

//
// Return 1 if static, 0 if dynamic content
// Calculates filename (and cgiargs, for dynamic) from uri
//
int request_parse_uri(char *uri, char *filename, char *cgiargs) {
    char *ptr;
    
    // [added] security: the request must stay inside the base directory,
    // so reject any path containing ".." (conservative but simple)
    if (strstr(uri, "..") != NULL)
	return -1;
    
    if (!strstr(uri, "cgi")) { 
	// static
	strcpy(cgiargs, "");
	sprintf(filename, ".%s", uri);
	if (uri[strlen(uri)-1] == '/') {
	    strcat(filename, "index.html");
	}
	return 1;
    } else { 
	// dynamic
	ptr = index(uri, '?');
	if (ptr) {
	    strcpy(cgiargs, ptr+1);
	    *ptr = '\0';
	} else {
	    strcpy(cgiargs, "");
	}
	sprintf(filename, ".%s", uri);
	return 0;
    }
}

//
// Fills in the filetype given the filename
//
void request_get_filetype(char *filename, char *filetype) {
    if (strstr(filename, ".html")) 
	strcpy(filetype, "text/html");
    else if (strstr(filename, ".gif")) 
	strcpy(filetype, "image/gif");
    else if (strstr(filename, ".jpg")) 
	strcpy(filetype, "image/jpeg");
    else 
	strcpy(filetype, "text/plain");
}

void request_serve_dynamic(int fd, char *filename, char *cgiargs) {
    char buf[MAXBUF], *argv[] = { NULL };
    
    // The server does only a little bit of the header.  
    // The CGI script has to finish writing out the header.
    sprintf(buf, ""
	    "HTTP/1.0 200 OK\r\n"
	    "Server: OSTEP WebServer\r\n");
    
    write_or_die(fd, buf, strlen(buf));
    
    pid_t pid = fork_or_die();                       // [changed] keep the pid ...
    if (pid == 0) {                                  // child
	setenv_or_die("QUERY_STRING", cgiargs, 1);   // args to cgi go here
	dup2_or_die(fd, STDOUT_FILENO);              // make cgi writes go to socket (not screen)
	extern char **environ;                       // defined by libc 
	execve_or_die(filename, argv, environ);
    } else {
	waitpid(pid, NULL, 0);                       // [changed] ... and wait for that child only:
	                                             // with many worker threads, wait(NULL) could
	                                             // reap a CGI child belonging to another thread
    }
}

void request_serve_static(int fd, char *filename, int filesize) {
    int srcfd;
    char *srcp, filetype[MAXBUF], buf[MAXBUF];
    
    request_get_filetype(filename, filetype);
    srcfd = open_or_die(filename, O_RDONLY, 0);
    
    // Rather than call read() to read the file into memory, 
    // which would require that we allocate a buffer, we memory-map the file
    srcp = mmap_or_die(0, filesize, PROT_READ, MAP_PRIVATE, srcfd, 0);
    close_or_die(srcfd);
    
    // put together response
    sprintf(buf, ""
	    "HTTP/1.0 200 OK\r\n"
	    "Server: OSTEP WebServer\r\n"
	    "Content-Length: %d\r\n"
	    "Content-Type: %s\r\n\r\n", 
	    filesize, filetype);
    
    write_or_die(fd, buf, strlen(buf));
    
    //  Writes out to the client socket the memory-mapped file 
    write_or_die(fd, srcp, filesize);
    munmap_or_die(srcp, filesize);
}

// [added] parse the request line + headers and stat the target file.
// Fills in *r; the result is served later by request_serve(). Used by the
// master thread for SFF (it needs the file size before scheduling).
void request_prepare(int fd, request_t *r) {
    struct stat sbuf;
    char buf[MAXBUF], version[MAXBUF];
    
    r->fd = fd;
    r->status = 0;
    r->size = 0;
    readline_or_die(fd, buf, MAXBUF);
    sscanf(buf, "%s %s %s", r->method, r->uri, version);
    printf("method:%s uri:%s version:%s\n", r->method, r->uri, version);
    
    if (strcasecmp(r->method, "GET")) {
	r->status = 501;
	return;
    }
    request_read_headers(fd);
    
    r->is_static = request_parse_uri(r->uri, r->filename, r->cgiargs);
    if (r->is_static < 0) {
	r->status = 403;                          // ".." in path
	return;
    }
    if (stat(r->filename, &sbuf) < 0) {
	r->status = 404;
	return;
    }
    r->mode = sbuf.st_mode;
    r->size = sbuf.st_size;
}

// [added] send the response for a request already parsed by request_prepare()
void request_serve(request_t *r) {
    int fd = r->fd;
    if (r->status == 501) {
	request_error(fd, r->method, "501", "Not Implemented", "server does not implement this method");
	return;
    }
    if (r->status == 403) {
	request_error(fd, r->uri, "403", "Forbidden", "path may not contain ..");
	return;
    }
    if (r->status == 404) {
	request_error(fd, r->filename, "404", "Not found", "server could not find this file");
	return;
    }
    
    if (r->is_static) {
	if (!(S_ISREG(r->mode)) || !(S_IRUSR & r->mode)) {
	    request_error(fd, r->filename, "403", "Forbidden", "server could not read this file");
	    return;
	}
	request_serve_static(fd, r->filename, r->size);
    } else {
	if (!(S_ISREG(r->mode)) || !(S_IXUSR & r->mode)) {
	    request_error(fd, r->filename, "403", "Forbidden", "server could not run this CGI program");
	    return;
	}
	request_serve_dynamic(fd, r->filename, r->cgiargs);
    }
}

// handle a request
// [changed] now simply prepare + serve (same behaviour as the original)
void request_handle(int fd) {
    request_t r;
    request_prepare(fd, &r);
    request_serve(&r);
}
```

---

## 3. Verification
**Concurrency**: 4 simultaneous requests for `spin.cgi?1` (each takes 1 s):

| Server | Total time |
|---|---|
| `-t 1 -b 4` | **4.01 s** (serialised) |
| `-t 4 -b 8` | **1.01 s** (parallel) |

**Scheduling**: one worker (`-t 1`), kept busy by `spin.cgi?2`, while `big.txt` (5 MB), `index.html` (16 B) and `small.txt` (6 B) arrive in that order. Service order from the server log:

| FIFO | SFF |
|---|---|
| spin.cgi → **big.txt** → index.html → small.txt | spin.cgi → **small.txt** → index.html → big.txt |

**Errors and security**:
```
GET /index.html       → 200, body <html>hi</html>
GET /nope.html        → HTTP/1.0 404 Not found
GET /../secret.txt    → HTTP/1.0 403 Forbidden   (path may not contain ..)
```

> ⚠️ SFF can **starve** large files (the spec says so too), and the master doing the parsing means one slow client can stall `accept()`. A fix would be a separate parser pool, or aging (adding waiting time to the priority).
