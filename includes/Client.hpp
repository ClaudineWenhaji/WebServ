#ifndef CLIENT_HPP
# define CLIENT_HPP

#include "Server.hpp"
#include "HttpParser.hpp"

#include <sys/types.h>
#include <unistd.h>
#include <string>


class Client
{
    private:
        int             _client_socket;
        int             _server_fd;
        HttpParser      _parser;

        std::string     _writeBuffer;
        bool            _closeAfterWrite;
    
    public:
        Client(int fd, int server_fd);
        ~Client(); 

        int getFd() const;
        int getServerFd() const;
        HttpParser& getParser();

        void               appendWriteData(const std::string &data);
        bool               hasPendingWrite() const;
        const std::string &getWriteBuffer() const;
        void               eraseWriteData(size_t len);

        void setCloseAfterWrite(bool closeAfter);
        bool shouldCloseAfterWrite() const;
};

#endif
