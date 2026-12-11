<p align="center"><i>This project has been created as part of the 42 curriculum by clwenhaj, rhorace and vnaoussi.</i></p>

# <h1 align="center">*WEBSERV*</h1>

## Description

**WebServ** is a non-blocking HTTP/1.1 web server written in **C++98** as part of the 42 curriculum. The goal is to understand the internals of the HTTP protocol and network programming by building an RFC-compliant server capable of handling real web browsers and concurrent client connections.

Built around a single **poll()**event loop with non-blocking file descriptors, the server manages multiple listening `(interface, port)` endpoints, virtual host routing, incremental HTTP request parsing, static file serving, file uploads, custom error pages, HTTP redirections, cookie/session management and asynchronous CGI execution.

## Features

* **Single `poll()` Event Loop**: Multiplexes all listening sockets, active client connections, and CGI pipe descriptors simultaneously without blocking on I/O.

* **Configuration & Virtual Hosts**: Parses NGINX-inspired configuration files (`ConfigParser` / `ServerConfig`) supporting multiple server blocks, listening interfaces/ports, `client_max_body_size`, default error pages, route rules, directory listing, index files, upload directories, and HTTP redirections.

* **HTTP/1.1 Request & Response Pipeline**: Incremental request parsing (`HttpParser` / `RequestReceiver`), support for `GET`, `POST`, and `DELETE`, chunked/body size enforcement, `Connection: keep-alive` / `close` handling, and buffered partial writes (`ResponseSender`) using dynamic `POLLOUT` toggling.

* **Cookies & Session Management (Bonus)**: Parses incoming `Cookie` headers, issues `Set-Cookie` response headers, and maintains server-side session state across requests.

* **Asynchronous CGI Execution**: Executes CGI scripts (`CgiHandler`) via `fork()` and `execve()` with non-blocking pipes, standard `CGI/1.1` and `HTTP_*` environment variables, working directory adjustment, timeout handling (`504 Gateway Timeout`), error handling (`502 Bad Gateway`), and orphan process cleanup.

* **Resilience & Signal Handling**: Handles `SIGINT` and `SIGTERM` for graceful shutdown, ignores `SIGPIPE` (`SIG_IGN` / `MSG_NOSIGNAL`), and automatically closes idle client connections upon timeout expiration.

## Instructions

### Compilation

From the root of the repository, the project compiles under strict **C++98** flags (`-Wall -Wextra -Werror -std=c++98`):

```bash
make            # Compiles
```

Additional Makefile targets:

```bash
make clean      # Remove object files (.o)
make fclean     # Remove object files and the executable 
make re         # Clean and rebuild from scratch
```

### Execution

Launch the server by providing a configuration file path:

```bash
./webserv <config_file>
```
Example using a default configuration:
```bash
./webserv config/default.conf
```

### Project Structure

```text
├── config/                  # Configuration files (.conf)
├── includes/                # C++98 header files
├── srcs/
│   ├── Config/              # Configuration parsing and validation (ConfigParser, ServerConfig)
│   ├── Network/             # Sockets, poll() loop, Client, RequestReceiver, ResponseSender
│   ├── cgi/                 # CGI execution, environment setup, pipes, and output parsing (CgiHandler)
│   ├── Cookie/              # Cookie parsing, Set-Cookie generation, and session management
│   ├── http/                # HTTP parser, router, request handlers, and response builder
│   └── main.cpp             # Entry point, signal setup, and server startup
└── Makefile
```

### Usage & Testing Examples

* **Static resources & routing (`GET`)**:
  ```bash
  curl -i http://127.0.0.1:8080/
  ```
* **File upload (`POST`) and deletion (`DELETE`)**:
  ```bash
  curl -i -X POST -F "file=@./test.txt" http://127.0.0.1:8080/upload
  curl -i -X DELETE http://127.0.0.1:8080/upload/test.txt
  ```
* **Cookies & session persistence**:
  ```bash
  # Save Set-Cookie header from the server into cookies.txt
  curl -i -c cookies.txt http://127.0.0.1:8080/
  # Send the stored session cookie back on subsequent requests
  curl -i -b cookies.txt http://127.0.0.1:8080/
  ```
* **CGI execution (`GET` with query string & `POST` body)**:
  ```bash
  curl -i "http://127.0.0.1:8080/cgi-bin/test.py?foo=bar"
  curl -i -X POST -d "key=value" http://127.0.0.1:8080/cgi-bin/test.py
  ```
* **Memory & file descriptor checks**:
  ```bash
  valgrind --leak-check=full --show-leak-kinds=all --track-fds=yes ./webserv config/default.conf
  ```

### Authors & Workflow

Built as a team project, splitting work across dedicated Git branches (networking/sockets, HTTP routing, configuration, CGI and Cookie) and integrating changes cleanly after testing.

## Resources

<u>**Documentation & References**</u>

- [Socket Programming in C++](https://www.geeksforgeeks.org/cpp/socket-programming-in-cpp/)

- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/html/split/)

- [Linux Manual Page](https://man7.org/linux/man-pages/man2/) 

- [NGINX: Beginner's Guide](https://nginx.org/en/docs/beginners_guide.html)

- [Input and Output POLLING](https://docs.oracle.com/cd/E19683-01/806-6546/appmech3-36724/index.html)

- [1. RFC 9110 / RFC 9112 HTTP Semantics & HTTP/1.1](https://www.rfc-editor.org/rfc/rfc9110.html) 

- [2. RFC 9110 / RFC 9112 HTTP Semantics & HTTP/1.1](https://www.rfc-editor.org/rfc/rfc9112.html)

- [CGI - Common Gateway Interface: Variables d'environnment](https://fr.wikipedia.org/wiki/Variables_d%27environnement_CGI)

<u>**AI**</u> has been used to:
- Clarifying concepts
- Understanding edge cases in parsing and expansion
- Assisting in debugging specific issues
- test all possible cases