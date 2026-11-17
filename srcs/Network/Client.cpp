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

/*std::string& Client::getBuffer() 
{
    return _request_buffer;
}
void Client::appendData(const char* data, size_t size) 
{
    _request_buffer.append(data, size);
}*/

HttpParser& Client::getParser()
{
     return _parser;
}

/*void Client::clearBuffer()
{
    _request_buffer.clear();
}*/

Client::~Client() 
{
    if (_client_socket != -1)
        close(_client_socket);
}

