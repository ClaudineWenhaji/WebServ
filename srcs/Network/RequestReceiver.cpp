#include "../../includes/RequestReceiver.hpp"
#include "../../includes/HttpHandler.hpp"
#include "../../includes/HttpParser.hpp"
#include "../../includes/HttpResponse.hpp"
#include "../../includes/Client.hpp"
#include <sys/socket.h>
#include <iostream>
#include <sstream>

// SELECTION DES CONFIGURATIONS: toLowerCopy, stripPort, selectServerConfig
namespace
{
    // par exple Host en minuscule
    std::string toLowerCopy(const std::string &str)
    {
        std::string out = str;
        for (size_t i = 0; i < out.size(); ++i)
        {
            if (out[i] >= 'A' && out[i] <= 'Z')
                out[i] = static_cast<char>(out[i] - 'A' + 'a');
        }
        return out;
    }
    // localhost:8080 en localhost
    std::string stripPort(const std::string &hostHeader)
    {
        size_t pos = hostHeader.find(':');
        if (pos == std::string::npos)
            return hostHeader;
        return hostHeader.substr(0, pos);
    }
}

RequestReceiver::RequestReceiver(const std::vector<ServerConfig> &configs, const std::map<int, std::vector<ServerConfig> > &listenMap)
    : _configs(configs), _listenToConfigs(listenMap) {}

// +sieurs blocs server peuvent ecouter sur la meme adresse IP et le même port 
// (par ex 127.0.0.1:8080), tt en ayant des server_name differents (comme dans NGINX)
// host permet de selectionner le bloc server dont serverNames correspond a host

// selectServerConfig retrouve les configs liees a server_fd, 
// cherche une correspondance dans serverNames avec le Host de la requete
// et retombe sur la 1ere config candidate (candidates[0]) par défaut.

const ServerConfig& RequestReceiver::selectServerConfig(int server_fd, const HttpRequest& req) const
{
    std::map<int, std::vector<ServerConfig> >::const_iterator it = _listenToConfigs.find(server_fd);
    if (it == _listenToConfigs.end() || it->second.empty())
        return _configs[0];

    const std::vector<ServerConfig> &candidates = it->second;
    std::string host = toLowerCopy(stripPort(req.getHeader("host")));

    if (!host.empty())
    {
        for (size_t i = 0; i < candidates.size(); ++i)
        {
            for (size_t j = 0; j < candidates[i].serverNames.size(); ++j)
            {
                if (toLowerCopy(candidates[i].serverNames[j]) == host)
                    return candidates[i];
            }
        }
    }
    return candidates[0];
}

// LECTURE ET PARSING DES REQUETES
void RequestReceiver::processCompleteRequest(struct pollfd &pfd, Client &client, ResponseSender &sender)
{
    // Je recupere le parseur et la requete analysee
    HttpParser& parser = client.getParser();
    const HttpRequest& req = parser.getRequest();
    
    // Je selectionne la bonne config serveur (Host)
    const ServerConfig& serverCfg = selectServerConfig(client.getServerFd(), req);
    parser.setMaxBodySize(serverCfg.maxBodySize);

    // je recoit la config du serveur et prepare la reponse HTTP 
    HttpHandler handler(serverCfg);
    HttpResponse res = handler.handleRequest(req);

    // Gestion du Keep-Alive
    bool closeAfter(toLowerCopy(req.getHeader("connection")) == "close");
    if (closeAfter)
        res.setHeader("Connection", "close");

    // Mise en file de la reponse (ResponseSender)
    sender.queueResponse(pfd, client, res, closeAfter);

    // Reinitialiser le parseur pour la prochaine requete sur la meme connection
    parser.reset();

    // si on laisse une connexion ouverte sans vider le buffer ou reset le parseur
    // la requete precedente reste stockee dans le buffer
    // si le meme client envoie une 2e requete plus tard
    // buffer = ancienne requete + nouvelle requete
    // donc il faut vider sinon le parseur aura des problemes
}

void RequestReceiver::sendParseErrorResponse(struct pollfd &pfd, Client &client, int error_code, ResponseSender &sender)
{
    std::cerr << "HTTP Parsing Error: code " << error_code << std::endl;

    HttpResponse res;
    res.setStatusCode(error_code);

    std::stringstream err_body;
    err_body << "<h1>HTTP Error " << error_code << "</h1>";
    res.setBody(err_body.str());
    res.setHeader("Content-Type", "text/html");
    res.setHeader("Connection", "close");

    sender.queueResponse(pfd, client, res, true);

}

bool RequestReceiver::receiveAndProcess(struct pollfd &pfd, Client &client, ResponseSender &sender)
{
    int client_fd = pfd.fd;
    char buffer[1024];

    // recv(): Lit les octets envoyes par le client jusqu'a sizeof(buffer) - 1 
    // et les stocke dans buffer
    ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer) - 1, 0);
    std::cout << "recv " << bytes_read << " bytes on fd " << client_fd << std::endl;
    if (bytes_read <= 0)
    {
        if (bytes_read == 0)    // deconnexion propre
        {
            std::cout << "Client (fd: " << client_fd << ") disconnected cleanly from server fd: " 
                    << client.getServerFd() << std::endl;
        }
        else                    // erreur de lecture
        {
            std::cerr << "Error: recv returned " 
                      << bytes_read << " on fd" << client_fd << std::endl;
        }
        return true;
    }

    HttpParser& parser = client.getParser();
    const ServerConfig& serverCfg = selectServerConfig(client.getServerFd(), parser.getRequest());
    parser.setMaxBodySize(serverCfg.maxBodySize); // met a jour maxBodySize selon la config selectionnee

    std::string remaining(buffer, static_cast<size_t>(bytes_read));

    // J'alimente le parseur avec les donnees clients brutes recues
    while (!remaining.empty())
    {
        size_t consumed = 0;
        HttpParser::ParseResult result = parser.feed(remaining, consumed);
        if (consumed > remaining.size())
            consumed = remaining.size();
        remaining.erase(0, consumed);

        if (result == HttpParser::PARSE_COMPLETE)
        {
            std::cout << "Complete HTTP request received!" << std::endl;
            processCompleteRequest(pfd, client, sender);
            continue;
        }
        if (result == HttpParser::PARSE_INCOMPLETE)
        {
            std::cout << "Request incomplete, waiting for more data..." << std::endl;
            return false;
        }
        int errCode = parser.getErrorCode();
        if (errCode == 0)
            errCode = 400;
        sendParseErrorResponse(pfd, client, errCode, sender);
        parser.reset();
        return false;
    }
    return false;
}