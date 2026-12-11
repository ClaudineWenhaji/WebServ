// initialise les sockets d'écoute à partir de la configuration, 
// accepte les clients, 
// dispatche les événements réseau et CGI vers les bons gestionnaires (_receiver, _sender, _cgiManager), 
// nettoie les connexions/timeouts et libère les ressources à l'arrêt.

#include "../../includes/Server.hpp"
#include "../../includes/Client.hpp"

#include <poll.h>
#include <csignal>
#include <ctime>

extern volatile sig_atomic_t g_running;


void Server::runServer()
{   
    while (g_running)
    {
        // Le serveur se met en pause et attend qu'un evenement se produise sur l'un des fds surveilles
        // int poll(struct pollfd *fds, nnfds_t nfds, int timeout)

        if (_poll_fds.empty())
            break;
        
        int num_events = poll(&_poll_fds[0], _poll_fds.size(), POLL_TIMEOUT_MS);

        if (!g_running)
            break;

        if (num_events < 0)
            break;

        std::vector<int> pendingCgiFds; // pour memoriser les clients ayant demarre un CGI 

        // une fois le serveur reveille par poll, on parcourt tous les fds pour voir lesquels ont une activite (revents)
        size_t i = 0;
        while (i < _poll_fds.size())
        {
            handlePollEntry(i, pendingCgiFds);
        }

        // apres la passe sur _poll_fds
        // Enregistre les nouveaux fds CGI des clients dans pendingCgiFds
        performLoopMaintenance(pendingCgiFds);
    }
}

bool Server::handlePollEntry(size_t &i, std::vector<int> &pendingCgiFds)
{
    if (_poll_fds[i].fd == -1)
    {
        ++i;
        return false;
    }
    // délègue revents à _cgiManager.handleCgiEvent(...) 
    // pour lire/écrire sur les pipes du CGI
    if (_cgiManager.isCgiFd(_poll_fds[i].fd))
    {
        if (_poll_fds[i].revents != 0)
        {
            _cgiManager.handleCgiEvent(_poll_fds[i].fd, _poll_fds[i].revents);
        }

        ++i;
        return false;
    }

    bool removed = false;                               // removed:  pour ne pas faire ++i si l'elt i a ete supprime et _poll_fds decale                                                        // sert à savoir si l'elt i vient d'etre efface de _poll_fds
            
    // Si evenement de lecture (POLLIN)
    if (_poll_fds[i].revents & POLLIN)
    {
        int current_fd = _poll_fds[i].fd;

        if (isServerSocket(current_fd))                 // s'il provient du serveur,
            acceptNewConnection(current_fd);            // on fait un accept pour creer un lien avec le client
        else
            removed = handleClientRead(i, current_fd, pendingCgiFds);  
    }

    // Si evenement d'ecriture (POLLOUT non supprime et socket_client)
    if (!removed && i < _poll_fds.size() && (_poll_fds[i].revents & POLLOUT))
    {
        if (!isServerSocket(_poll_fds[i].fd))
        {
            std::map<int, Client*>::iterator it = _clients.find(_poll_fds[i].fd);

            if (it == _clients.end())
                removed = removeClient(i);
            else if (_sender.handleClientWrite(_poll_fds[i], *(it->second)))
                removed = removeClient(i);
        }
    }

    // Si non supprime, removeClient
    if (!removed && i < _poll_fds.size() && (_poll_fds[i].revents & (POLLERR | POLLHUP | POLLNVAL)))
    {
        if (!isServerSocket(_poll_fds[i].fd))
            removed = removeClient(i);
    }

    if (!removed)   // rien n'a ete efface, on passe a l'elt suivant
        ++i;
    return removed;
}

bool Server::handleClientRead(size_t &i, int current_fd, std::vector<int> &pendingCgiFds)
{
    std::map<int, Client*>::iterator it = _clients.find(current_fd);
    if (it == _clients.end())
    {
        return removeClient(i);
    }
    
    Client *client = it->second;
    if (_receiver.receiveAndProcess(_poll_fds[i], *client, _sender))
    {
        return removeClient(i);
    }

    if (client->hasCgi())
    {                 
        // pdt le parcours de _poll_fds, on ne modifie pas _poll_fds avec de nouveaux fds CGI
        // On memorise plutot les clients qui ont demarre un CGI 
                            
        pendingCgiFds.push_back(current_fd);
    }
    return false;
}

void Server::performLoopMaintenance(const std::vector<int> &pendingCgiFds)
{
    // apres la passe sur _poll_fds
    // Enregistre les nouveaux fds CGI des clients dans pendingCgiFds
    for (size_t j = 0; j < pendingCgiFds.size(); ++j)
    {
        std::map<int, Client*>::iterator it = _clients.find(pendingCgiFds[j]);
        if (it != _clients.end() && it->second != NULL && it->second->hasCgi())
            _cgiManager.registerClientCgi(*(it->second));
    }

    _cgiManager.checkCgiProcesses();                          // (fin de processus / waitpid / finalisation 200/502)
    _cgiManager.checkOrphanCgis();                            // (504 timeout ou client parti)
    compactPollFds();                                         // compacte les entrees marquees fd == -1
    checkClientTimeouts(std::time(NULL), CLIENT_TIMEOUT_SEC); // expulse les clients inactifs
}
