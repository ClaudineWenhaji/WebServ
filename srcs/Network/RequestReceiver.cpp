#include "../../includes/RequestReceiver.hpp"
#include "../../includes/HttpHandler.hpp"
#include "../../includes/HttpParser.hpp"
#include "../../includes/HttpResponse.hpp"
#include "../../includes/Client.hpp"
#include "../../includes/utils.hpp"
#include "../../includes/w_color.hpp"
#include <sys/socket.h>
#include <iostream>
#include <limits>

RequestReceiver::RequestReceiver(const Router &router,
        const std::map<int, std::pair<std::string, int> > &fdToEndpoint)
    : _router(router), _fdToEndpoint(fdToEndpoint) {}

// Infos dont le Router a besoin : méthode, URI, Host, endpoint d'écoute, taille du body.
Router::MiniRequest RequestReceiver::_buildMiniRequest(const Client &client,
        const HttpRequest &req) const
{
    Router::MiniRequest mRequest;

    mRequest.method = req.getMethod();
    mRequest.uri = req.getUri();
    mRequest.host = req.getHeader("host");
    std::map<int, std::pair<std::string, int> >::const_iterator it =
        _fdToEndpoint.find(client.getServerFd());
    if (it != _fdToEndpoint.end())
        mRequest.listenSocket = it->second;
    mRequest.contentLengthSet = req.hasHeader("content-length");
    if (mRequest.contentLengthSet)
        mRequest.contentLength = strToSizeT(req.getHeader("content-length"));
    return (mRequest);
}

// Headers complets : la route est calculée une seule fois et gardée dans le Client.
// Retourne true si une réponse anticipée a été mise en file (on arrête de lire).
bool RequestReceiver::_onHeadersComplete(struct pollfd &pfd, Client &client,
        ResponseSender &sender)
{
    HttpParser& parser = client.getParser();
    Router::Result r = _router.route(_buildMiniRequest(client, parser.getRequest()));
    client.setRoute(r);

    // Refus du Router alors qu'un body est attendu : on répond tout de suite
    // et on ferme, sinon le body serait lu comme une nouvelle requête.
    // Sans body, on laisse le chemin normal (keep-alive possible).
    if (parser.getState() != HttpParser::STATE_COMPLETE
            && (r.action == Router::ACT_ERROR || r.action == Router::REDIRECTION))
    {
        HttpResponse res = HttpHandler(_router).handle(parser.getRequest(), r);
        res.setHeader("Connection", "close");
        sender.queueResponse(pfd, client, res, true);
        pfd.events &= ~POLLIN;
        return true;
    }

    // Limite de la location ; 0 = pas de limite (comme le Router).
    parser.setMaxBodySize(r.maxBodySize == 0
            ? std::numeric_limits<size_t>::max() : r.maxBodySize);
    return false;
}

/*void RequestReceiver::processCompleteRequest(struct pollfd &pfd, Client &client,
        ResponseSender &sender)
{
    HttpParser& parser = client.getParser();
    const HttpRequest& req = parser.getRequest();
    std::cout << " Method: " << req.getMethod() << std::endl;
    std::cout << " URI:    " << req.getUri() << std::endl;

    HttpResponse res = HttpHandler(_router).handle(req, client.getRoute());

    // Gestion du Keep-Alive
    bool closeAfter = (toLower(req.getHeader("connection")) == "close");
    if (closeAfter)
    {
        res.setHeader("Connection", "close");
        pfd.events &= ~POLLIN;
    }
    sender.queueResponse(pfd, client, res, closeAfter);

    // Prochaine requête sur la même connexion : parser et route remis à zéro,
    // sinon l'ancienne requête resterait dans le buffer du parser.
    parser.reset();
    client.setRoute(Router::Result());
}*/

void RequestReceiver::processCompleteRequest(struct pollfd &pfd, Client &client, ResponseSender &sender)
{
    HttpParser &parser = client.getParser();
    const HttpRequest &req = parser.getRequest();

    std::cout << " Method: " << CYAN << req.getMethod() << RESET << std::endl;
    std::cout << " URI:    " << YELLOW << req.getUri() << RESET << std::endl;

    // Traitement CGI
    // bien verifier que l'action est CGI avant d'appeler HttpHanler::handle
    // a travers errorResponse
    if (client.getRoute().action == Router::CGI)
    {
        // l'execution d'un script externe (fork, execve + lecture/ecriture sur des pipes)
        // peut prendre +sieurs tours de poll, on va traiter le CGI de facon asynchrone
        // on ne passe pas Http::handle (qui est synchrone er renvoie HttpResponse immediatement)
        if (!client.startCgi(req))
        {
            HttpResponse res = HttpHandler(_router).errorResponse(
                client.getRoute().server, 500);

            res.setHeader("Connection", "close");

            sender.queueResponse(pfd, client, res, true);
        }

        pfd.events &= ~POLLIN; // pdt que le CGI tourne (ou une erreur en cours d'envoi)
                                // on ne veut pas lire de nvlles donnees entrantes sur cette connexion client

        return;
    }

    // Traitement HTTP classique
    HttpResponse res = HttpHandler(_router).handle(
        req, client.getRoute());

    // Gestion du Keep-Alive
    bool closeAfter =
        (toLower(req.getHeader("connection")) == "close");

    if (closeAfter)
    {
        res.setHeader("Connection", "close");
        pfd.events &= ~POLLIN;
    }

    sender.queueResponse(pfd, client, res, closeAfter);

    parser.reset();
    client.setRoute(Router::Result());
}

void RequestReceiver::sendParseErrorResponse(struct pollfd &pfd, Client &client,
        int error_code, ResponseSender &sender)
{
    std::cerr << "HTTP Parsing Error: code " << error_code << std::endl;

    // server peut être NULL si l'erreur arrive avant la fin des headers
    HttpResponse res = HttpHandler(_router).errorResponse(
            client.getRoute().server, error_code);
    res.setHeader("Connection", "close");
    sender.queueResponse(pfd, client, res, true);
    pfd.events &= ~POLLIN;
}

// Un seul recv par passage dans poll. Retourne true si le client doit être supprimé.
bool RequestReceiver::receiveAndProcess(struct pollfd &pfd, Client &client,
        ResponseSender &sender)
{
    int client_fd = pfd.fd;
    char buffer[bufferSize];

    ssize_t bytes_read = recv(client_fd, buffer, sizeof(buffer), 0);
    if (bytes_read <= 0)
    {
        if (bytes_read == 0)    // deconnexion propre
            std::cout   << BG_CYAN
                        << "Client (fd: "
                        << client_fd
                        << ") disconnected cleanly from server fd: "
                        << client.getServerFd()
                        << RESET << std::endl << std::endl;
        else                    
            std::cerr << "Client (fd: " << client_fd
                      << ") closed or reset connection during recv." << std::endl;
        return true;
    }

    client.updateActivity();

    HttpParser& parser = client.getParser();
    std::string remaining(buffer, static_cast<size_t>(bytes_read));

    while (!remaining.empty() && !client.shouldCloseAfterWrite())
    {
        size_t consumed = 0;
        HttpParser::ParseResult result = parser.feed(remaining, consumed);
        if (consumed > remaining.size())
            consumed = remaining.size();
        remaining.erase(0, consumed);

        if (result == HttpParser::PARSE_HEADERS_COMPLETE)
        {
            if (_onHeadersComplete(pfd, client, sender))
                return false;
            if (parser.getState() == HttpParser::STATE_ERROR)
                result = HttpParser::PARSE_ERROR;
            else if (parser.getState() == HttpParser::STATE_COMPLETE)
                result = HttpParser::PARSE_COMPLETE;
            else
                continue;
        }

        if (result == HttpParser::PARSE_COMPLETE)
        {
            processCompleteRequest(pfd, client, sender);

            if (client.hasCgi())
                return false;

            continue;
        }
        if (result == HttpParser::PARSE_INCOMPLETE)
            return false;

        int errCode = parser.getErrorCode();
        sendParseErrorResponse(pfd, client, errCode ? errCode : 400, sender);
        return false;
    }
    return false;
}
