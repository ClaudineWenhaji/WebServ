#include "../../includes/Client.hpp"

#include <vector>

Client::Client(int fd) : _fd(fd) {}

Client::~Client() 
{
    if (_fd != -1)
        close(_fd);
}

int Client::getFd() const 
{
    return _fd;
}

std::string& Client::getBuffer() 
{
    return _request_buffer;
}
void Client::appendData(const char* data, size_t size) 
{
    _request_buffer.append(data, size);
}
