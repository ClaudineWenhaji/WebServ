https://www.geeksforgeeks.org/cpp/socket-programming-in-cpp/

https://beej.us/guide/bgnet/html/split/

https://man7.org/linux/man-pages/man2/ Linux Manual Page

https://nginx.org/en/docs/beginners_guide.html

https://docs.oracle.com/cd/E19683-01/806-6546/appmech3-36724/index.html


*This project has been created as part of the 42 curriculum by <login1>.*

# webserv

## Description

`webserv` is a lightweight HTTP/1.x web server implemented in C++98 as part of the 42 curriculum. It uses a single non-blocking I/O multiplexing loop (`poll()`) to handle multiple listening sockets and concurrent client connections without blocking or crashing under load.

Key features include:
- Configuration-driven virtual/multi-port servers, routes (`location`), allowed HTTP methods (`GET`, `POST`, `DELETE`, etc.), directory listing (`autoindex`), default index files, HTTP redirections, custom/default error pages, and request body size limits.
- Static file serving, file uploads, and CGI execution.
- Graceful signal handling (`SIGINT` / `SIGTERM` and ignored `SIGPIPE`) and clean resource/file-descriptor cleanup.

## Instructions

### Compilation

From the root of the repository, compile the project with `make` (compiled with `c++` and `-Wall -Wextra -Werror -std=c++98`):

```bash
make