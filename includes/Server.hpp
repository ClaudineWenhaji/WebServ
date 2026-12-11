#ifndef SERVER_HPP
# define SERVER_HPP

#define POLL_TIMEOUT_MS 1000
#define CLIENT_TIMEOUT_SEC 30

#include "ServerConfig.hpp"
#include "Router.hpp"
#include "RequestReceiver.hpp"
#include "ResponseSender.hpp"
#include "CgiManager.hpp"

#include <poll.h>
#include <vector>
#include <map>
#include <string>
#include <utility>
#include <csignal>

class Client;
class CgiHandler;


extern volatile sig_atomic_t g_running;

// Surveiller les sockets et les pipes avec poll()
class Server
{
    private:
        std::vector<ServerConfig>                       _configs;
        Router                                          _router;
        std::vector<int>                                _server_sockets;
        // fd d'écoute -> (interface, port), utilisé par le Router
        std::map<int, std::pair<std::string, int> >     _fdToEndpoint;
        std::vector<struct pollfd>                      _poll_fds;
        std::map<int, Client*>                          _clients;
        std::map<int, int>                              _cgiFds; // AJOUT
        std::vector<CgiHandler*>                        _orphanCgis;

        CgiManager                                      _cgiManager;

        RequestReceiver                                 _receiver;
        ResponseSender                                  _sender;

        void    closeServerSockets();
        bool    isServerSocket(int fd) const;
        void    acceptNewConnection(int server_fd);
        bool    removeClient(size_t i);
        void    checkClientTimeouts(time_t now, int timeoutSec);

        bool    handlePollEntry(size_t &i, std::vector<int> &pendingCgiFds);
        bool    handleClientRead(size_t &i, int current_fd, std::vector<int> &pendingCgiFds);
        void    performLoopMaintenance(const std::vector<int> &pendingCgiFds);

        //AJOUT
        bool isCgiFd(int fd) const; // déterminer si un descripteur appartient à un CGI
        void registerCgiFd(int fd, int clientFd, short events);
        void unregisterCgiFd(int fd);
        Client *getCgiClient(int fd) const;

        void handleCgiEvent(int fd, short revents); // Traiter les évènements CGI
        void compactPollFds();

        void checkCgiProcesses();
        void detachClientCgi(Client &client);
        void checkOrphanCgis();
        void registerClientCgi(Client &client);
        void finalizeCgi(Client &client); // responsable de la finalisation du traitement CGI

    public:
        explicit Server(const std::vector<ServerConfig> &configs);
        ~Server();

        void runServer();
};

#endif
