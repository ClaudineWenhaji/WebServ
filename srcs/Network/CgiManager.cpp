#include "../../includes/CgiManager.hpp"
#include "../../includes/ResponseSender.hpp"
#include <cstddef>

// Fait le lien entre la boucle poll du Server 
// et les instances CgiHandler d'un client
CgiManager::CgiManager(std::vector<pollfd> &poll_fds,
                       std::map<int, Client*> &clients,
                       const Router &router,
                       ResponseSender &sender)
    : _pollFds(poll_fds),
      _clients(clients),
      _router(router),
      _sender(sender)
{
}

CgiManager::~CgiManager()
{
    cleanupAll();
}

// Determiner si un descripteur appartient à un CGI
bool CgiManager::isCgiFd(int fd) const
{
    return _cgiFds.find(fd) != _cgiFds.end();
}

void CgiManager::registerCgiFd(int fd, int clientFd, short events)
{
    if (fd < 0 || isCgiFd(fd))
        return;

    struct pollfd cgi_poll;

    cgi_poll.fd = fd;
    cgi_poll.events = events;
    cgi_poll.revents = 0;

    _pollFds.push_back(cgi_poll);
    _cgiFds[fd] = clientFd;
}

void CgiManager::unregisterCgiFd(int fd)
{
    _cgiFds.erase(fd);

    for (size_t i = 0; i < _pollFds.size(); ++i)
    {
        if (_pollFds[i].fd == fd)
        {
            _pollFds[i].fd = -1;
            _pollFds[i].events = 0;
            _pollFds[i].revents = 0;
            return;
        }
    }
}

void CgiManager::registerClientCgi(Client &client)
{
    if (!client.hasCgi())
        return;

    CgiHandler *cgi = client.getCgi();
    if (cgi == NULL)
        return ;

    int inputFd = cgi->getInputFd();
    int outputFd = cgi->getOutputFd();

    // Enregistrer le inputFd (ecriture vers le CGI -> POLLOUT)
    if (inputFd != -1)
        registerCgiFd(inputFd, client.getFd(), POLLOUT);

    // Enregistrer le output (lecture depuis le CGI -> POLLIN)
    if (outputFd != -1)
        registerCgiFd(outputFd, client.getFd(), POLLIN);
}


Client *CgiManager::getCgiClient(int fd) const
{
    std::map<int, int>::const_iterator cgiIt = _cgiFds.find(fd);

    if (cgiIt == _cgiFds.end())
        return NULL;

    std::map<int, Client*>::const_iterator clientIt =
        _clients.find(cgiIt->second);

    if (clientIt == _clients.end())
        return NULL;

    return clientIt->second;
}

//Traiter les évènements CGI
void CgiManager::handleCgiEvent(int fd, short revents)
{
    Client *client = getCgiClient(fd);

    if (client == NULL || !client->hasCgi())
    {
        unregisterCgiFd(fd);
        return;
    }

    CgiHandler *cgi = client->getCgi();

    int inputFd = cgi->getInputFd();
    int outputFd = cgi->getOutputFd();

    bool success = true;

    if (revents & POLLNVAL)
        success = false;

    else if (fd == inputFd)
    {
        if (revents & (POLLERR | POLLHUP))
            success = false;

        // Ecrire les donnees d'entree (POST / stdin)
        else if (revents & POLLOUT)
            success = cgi->writeInput();
    }
    else if (fd == outputFd)
    {
        if (revents & (POLLIN | POLLHUP))
            success = cgi->readOutput();

        else if (revents & POLLERR)
            success = false;
    }
    else
    {
        unregisterCgiFd(fd);
        return;
    }

    if (!success)
        cgi->fail();

    if (inputFd != -1 && cgi->getInputFd() == -1)
        unregisterCgiFd(inputFd);

    if (outputFd != -1 && cgi->getOutputFd() == -1)
        unregisterCgiFd(outputFd);
}

void CgiManager::checkCgiProcesses()
{
    std::map<int, Client *>::iterator it;

    for (it = _clients.begin(); it != _clients.end(); ++it)
    {
        Client *client = it->second;

        if (!client->hasCgi())
            continue;

        CgiHandler *cgi = client->getCgi();
        if (cgi == NULL)
            continue;

        int inputFd = cgi->getInputFd();
        int outputFd = cgi->getOutputFd();

        if (!cgi->checkProcess())
            cgi->fail();

        if (!cgi->isFinished())
            cgi->checkTimeout();

        if (inputFd != -1 && cgi->getInputFd() == -1)
            unregisterCgiFd(inputFd);

        if (outputFd != -1 && cgi->getOutputFd() == -1)
            unregisterCgiFd(outputFd);

        // Finalisation du CGI
        if (cgi->isFinished())
            finalizeCgi(*client);
    }
}

// Si un client se deconnecte ou expire avant la fin du CGI
// detachClientCgi detache CgiHandler du client
// appelle cgi->terminate() et le place dans _orphanCgis 
// pour le récolter dans checkOrphanCgis() 
void CgiManager::detachClientCgi(Client &client)
{
    if (!client.hasCgi())
        return;

    CgiHandler *cgi = client.getCgi();
    client.releaseCgi();

    if (cgi == NULL)
        return ;

    //_orphanCgis.push_back(cgi);
    //client.releaseCgi();

    int inputFd = cgi->getInputFd();
    int outputFd = cgi->getOutputFd();

    if (inputFd != -1)
        unregisterCgiFd(inputFd);

    if (outputFd != -1)
        unregisterCgiFd(outputFd);

    cgi->terminate();
    _orphanCgis.push_back(cgi);
}

void CgiManager::checkOrphanCgis()
{
    size_t i = 0;

    while (i < _orphanCgis.size())
    {
        CgiHandler *cgi = _orphanCgis[i];

        if (!cgi->checkProcess())
            cgi->fail();

        if (cgi->hasExited())
        {
            delete cgi;

            _orphanCgis.erase(_orphanCgis.begin() + i);
        }
        else
            ++i;
    }
}

void CgiManager::cleanupAll()
{
    for (std::size_t i = 0; i < _orphanCgis.size(); ++i)
        delete _orphanCgis[i];

    _orphanCgis.clear();
    _cgiFds.clear();
}


// responsable de la finalisation du traitement CGI
// convertit le resultat du CGI en HttpResponse
void CgiManager::finalizeCgi(Client &client)
{
    CgiHandler *cgi = client.getCgi();

    if (cgi == NULL || !cgi->isFinished())
        return;

    HttpResponse response;
    HttpHandler handler(_router);

    if (cgi->hasTimedOut())
    {
        response = handler.errorResponse(
            client.getRoute().server, 504);
    }
    else if (!cgi->isSuccessful())
    {
        response = handler.errorResponse(
            client.getRoute().server, 502);
    }
    else if (!cgi->buildResponse(response))
    {
        response = handler.errorResponse(
            client.getRoute().server, 502);
    }

    response.setHeader("Connection", "close");

    for (std::size_t i = 0; i < _pollFds.size(); ++i)
    {
        if (_pollFds[i].fd == client.getFd())
        {
            _pollFds[i].events &= ~POLLIN; // desactive POLLIN

            _sender.queueResponse(
                _pollFds[i], client, response, true);

            break;
        }
    }
    // reinitialise l'etat CGI/parser/route du client
    client.clearCgi();
    client.getParser().reset();
    client.setRoute(Router::Result());
}

