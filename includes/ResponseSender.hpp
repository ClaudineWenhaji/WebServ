#ifndef RESPONSESENDER_HPP
# define RESPONSESENDER_HPP

#include <poll.h>
#include "HttpResponse.hpp"

class Client;

// Transmettre la réponse au client
class ResponseSender
{
    public:
        ResponseSender() {};
        ~ResponseSender() {};

        void queueResponse(struct pollfd &pfd, Client &client, const HttpResponse &res, bool closeAfter);
        bool handleClientWrite(struct pollfd &pfd, Client &client);
};

#endif
