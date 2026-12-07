#ifndef REQUESTRECEIVER_HPP
# define REQUESTRECEIVER_HPP

#define bufferSize 1024

#include <poll.h>
#include <map>
#include <string>
#include <utility>
#include "HttpRequest.hpp"
#include "Router.hpp"
#include "ResponseSender.hpp"

class Client;

// Orienter la requête vers le traitement approprié
class RequestReceiver
{
    public:
        RequestReceiver(const Router &router,
                const std::map<int, std::pair<std::string, int> > &fdToEndpoint);
        ~RequestReceiver() {};

        bool receiveAndProcess(struct pollfd &pfd, Client &client, ResponseSender &sender);

    private:
        const Router                                        &_router;
        const std::map<int, std::pair<std::string, int> >   &_fdToEndpoint;

        Router::MiniRequest _buildMiniRequest(const Client &client,
                const HttpRequest &req) const;
        bool    _onHeadersComplete(struct pollfd &pfd, Client &client,
                ResponseSender &sender);
        void    processCompleteRequest(struct pollfd &pfd, Client &client,
                ResponseSender &sender);
        void    sendParseErrorResponse(struct pollfd &pfd, Client &client,
                int error_code, ResponseSender &sender);
};

#endif
