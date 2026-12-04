#ifndef CLIENT_HPP
# define CLIENT_HPP

#include "HttpParser.hpp"
#include "Router.hpp"
#include "CgiHandler.hpp"

#include <sys/types.h>
#include <unistd.h>
#include <string>
#include <ctime>

// Posséder son instance de CgiHandler
class Client
{
    private:

        int             _client_socket;
        int             _server_fd;
        std::string     _writeBuffer;
        bool            _closeAfterWrite;

        HttpParser      _parser;
        Router::Result  _route;

        CgiHandler      *_cgi;

        std::time_t     _lastActivity;

    public:
        Client(int fd, int server_fd);
        ~Client();

        int                     getFd() const;
        int                     getServerFd() const;
        HttpParser&             getParser();
        void                    setRoute(const Router::Result& r);
        const Router::Result&   getRoute(void) const;

        void                    appendWriteData(const std::string &data);
        bool                    hasPendingWrite() const;
        const std::string&      getWriteBuffer() const;
        void                    eraseWriteData(size_t len);

        void                    setCloseAfterWrite(bool closeAfter);
        bool                    shouldCloseAfterWrite() const;

        bool                    startCgi(const HttpRequest &request);
        bool                    hasCgi() const;
        CgiHandler              *getCgi() const;
        void                    clearCgi();
        CgiHandler              *releaseCgi();

        void                    updateActivity();
        bool                    isTimedOut(std::time_t now, int timeoutSec) const;
};

#endif
