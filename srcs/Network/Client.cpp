#include "../../includes/Client.hpp"

#include <vector>

Client::Client(int fd) : _client_socket(fd) {}

int Client::getFd() const 
{
    return _client_socket;
}

std::string& Client::getBuffer() 
{
    return _request_buffer;
}
void Client::appendData(const char* data, size_t size) 
{
    _request_buffer.append(data, size);
}

void Client::clearBuffer()
{
    _request_buffer.clear();
}

Client::~Client() 
{
    if (_client_socket != -1)
        close(_client_socket);
}

