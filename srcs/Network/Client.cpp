#include "../../includes/Client.hpp"

#include <vector>

Client::Client(int fd, int server_fd) 
    : _client_socket(fd), _server_fd(server_fd), _closeAfterWrite(false) {}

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

void Client::appendWriteData(const std::string &data)
{
    _writeBuffer.append(data);
}

bool Client::hasPendingWrite() const
{
    return !_writeBuffer.empty();
}

const std::string &Client::getWriteBuffer() const
{
    return _writeBuffer;
}

void Client::eraseWriteData(size_t len)
{
    if (len >= _writeBuffer.size())
        _writeBuffer.clear();
    else
        _writeBuffer.erase(0, len);
}

void Client::setCloseAfterWrite(bool closeAfter)
{
    _closeAfterWrite = closeAfter;
}

bool Client::shouldCloseAfterWrite() const
{
    return _closeAfterWrite;
}

Client::~Client() 
{
    if (_client_socket != -1)
        close(_client_socket);
}

