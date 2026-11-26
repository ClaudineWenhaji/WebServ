#ifndef SERVER_HPP
# define SERVER_HPP

#include <poll.h>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "ServerConfig.hpp"
#include "RequestReceiver.hpp"
#include "ResponseSender.hpp"
#include <csignal>

class Client;

extern volatile sig_atomic_t g_running;

class Server
{
    private:     

        std::vector<ServerConfig>                    _configs;
        std::vector<int>                             _server_sockets;
        std::map<int, std::vector<ServerConfig> >    _listen_to_configs;
        std::vector<struct pollfd>                   _poll_fds;
        std::map<int, Client*>                       _clients;

        RequestReceiver                               _receiver;
        ResponseSender                                _sender;

        bool isServerSocket(int fd) const;
        //const ServerConfig& selectServerConfig(int server_fd, const HttpRequest &req) const;
    
        void acceptNewConnection(int server_fd);
        bool removeClient(size_t i);
        
        //bool handleDisconnectError(int client_fd, ssize_t bytes_read, size_t i);

        //void queueResponse(size_t i, Client *client, const HttpResponse &res, bool closeAfter);
        //bool processCompleteRequest(int client_fd, Client* client, size_t i);
        //bool sendParseErrorResponse(int client_fd, int error_code, size_t i);

       // bool handleClientData(size_t i);
        //bool handleClientWrite(size_t i);

    public:
        explicit Server(const std::vector<ServerConfig> &configs);
        ~Server();

        void runServer();
};

#endif
