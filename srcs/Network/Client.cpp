#include "../../includes/Client.hpp"

#include <vector>

Client::Client(int fd, int server_fd) : _client_socket(fd), _server_fd(server_fd) {}

int Client::getFd() const 
{
    return _client_socket;
}

int Client::getServerFd() const
{
    return _server_fd;
}

HttpParser& Client::getParser()
{
     return _parser;
}

Client::~Client() 
{
    if (_client_socket != -1)
        close(_client_socket);
}

