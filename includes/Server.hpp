#ifndef SERVER_HPP
# define SERVER_HPP

#include "Client.hpp"
#include "ServerConfig.hpp"
#include "HttpRequest.hpp"
#include "HttpResponse.hpp"

#include <poll.h>
#include <vector>
#include <map>
#include <cstddef>
#include <sys/types.h>
#include <csignal>


class Client;
class ServerConfig;
class HttpRequest;

extern volatile sig_atomic_t g_running;

class Server
{
    private:     

        std::vector<ServerConfig>                    _configs;
        std::vector<int>                             _server_sockets;
        std::map<int, std::vector<ServerConfig> >    _listen_to_configs;
        std::vector<struct pollfd>                   _poll_fds;
        std::map<int, Client*>                       _clients;

        //std::map<int, size_t>                       _socketConfig;

        bool isServerSocket(int fd) const;
        const ServerConfig& selectServerConfig(int server_fd, const HttpRequest &req) const;
    
        void acceptNewConnection(int server_fd);
        bool removeClient(size_t i);
        bool handleDisconnectError(int client_fd, ssize_t bytes_read, size_t i);

        void queueResponse(size_t i, Client *client, const HttpResponse &res, bool closeAfter);
        bool processCompleteRequest(int client_fd, Client* client, size_t i);
        bool sendParseErrorResponse(int client_fd, int error_code, size_t i);

        bool handleClientData(size_t i);
        bool handleClientWrite(size_t i);

    public:
        Server(const std::vector<ServerConfig> &configs);
        ~Server();

        void runServer();
};

#endif
