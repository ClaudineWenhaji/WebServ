#ifndef CGIMANAGER_HPP
# define CGIMANAGER_HPP

# include <vector>
# include <map>
# include <poll.h>

# include "Client.hpp"
# include "CgiHandler.hpp"
# include "HttpHandler.hpp"
# include "HttpResponse.hpp"
# include "Router.hpp"

class ResponseSender;

class CgiManager 
{
    private:
        std::vector<pollfd>        &_pollFds;
        std::map<int, Client*>     &_clients;
        const Router               &_router;
        ResponseSender             &_sender;
        std::map<int, int>          _cgiFds;
        std::vector<CgiHandler*>    _orphanCgis;  

        CgiManager(const CgiManager &other);
        CgiManager &operator=(const CgiManager &other);

        void registerCgiFd(int fd, int clientFd, short events);
        void unregisterCgiFd(int fd);
        Client *getCgiClient(int fd) const;

    public:
        CgiManager(std::vector<pollfd> &_poll_fds,
                std::map<int, Client*> &clients,
                const Router &router,
                ResponseSender &sender);
        ~CgiManager();

        bool isCgiFd(int fd) const;
        void registerClientCgi(Client &client);
        void handleCgiEvent(int fd, short revents);
        void checkCgiProcesses();
        void detachClientCgi(Client &client);
        void checkOrphanCgis();
        void finalizeCgi(Client &client);
        void cleanupAll();
};

#endif