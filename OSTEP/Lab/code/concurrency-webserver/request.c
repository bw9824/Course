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
