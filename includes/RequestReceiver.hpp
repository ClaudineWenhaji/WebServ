#ifndef REQUESTRECEIVER_HPP
# define REQUESTRECEIVER_HPP

#include <poll.h>
#include <map>
#include <string>
#include <vector>
#include "HttpRequest.hpp"
#include "ServerConfig.hpp"
#include "ResponseSender.hpp"

class Client;

class RequestReceiver 
{
    public:
        RequestReceiver(const std::vector<ServerConfig> &configs,
                        const std::map<int, std::vector<ServerConfig> > &listenMap);
        ~RequestReceiver() {};

        bool receiveAndProcess(struct pollfd &pfd, Client &client, ResponseSender &sender);

    private:
        const std::vector<ServerConfig> &_configs;
        const std::map<int, std::vector<ServerConfig> > &_listenToConfigs;

        const ServerConfig &selectServerConfig(int server_fd, const HttpRequest &req) const;
        void processCompleteRequest(struct pollfd &pfd, Client &client, ResponseSender &sender);
        void sendParseErrorResponse(struct pollfd &pfd, Client &client, int error_code, ResponseSender &sender);
};

#endif