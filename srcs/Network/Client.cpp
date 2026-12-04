#include "../../includes/Client.hpp"

Client::Client(int fd, int server_fd)
    : _client_socket(fd),
      _server_fd(server_fd),
      _closeAfterWrite(false),
      _cgi(NULL),
      _lastActivity(std::time(NULL)) {}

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

void    Client::setRoute(const Router::Result& r) {
    _route = r;
}

const Router::Result&   Client::getRoute(void) const {
    return (_route);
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

void Client::updateActivity()
{
    _lastActivity = std::time(NULL);
}

bool Client::isTimedOut(std::time_t now, int timeoutSec) const
{
    return (std::difftime(now, _lastActivity) >= static_cast<double>(timeoutSec));
}

Client::~Client()
{
    clearCgi();

    if (_client_socket != -1)
        close(_client_socket);
}

bool Client::startCgi(const HttpRequest &request)
{
    if (_cgi != NULL)
        return false;

    _cgi = new CgiHandler();

    if (!_cgi->start(request, _route))
    {
        clearCgi();
        return false;
    }

    return true;
}

bool Client::hasCgi() const
{
    return _cgi != NULL;
}

CgiHandler *Client::getCgi() const
{
    return _cgi;
}

void Client::clearCgi()
{
    delete _cgi;
    _cgi = NULL;
}

CgiHandler *Client::releaseCgi()
{
    CgiHandler *cgi = _cgi;

    _cgi = NULL;

    return cgi;
}
