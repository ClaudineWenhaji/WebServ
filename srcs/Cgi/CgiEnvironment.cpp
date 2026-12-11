// Preparation des Variables d'environnement CGI/1.1 (cle=valeur)
// construit les chemins, les variables CGI/1.1 
// et les tableaux char* passés à execve()

#include "../../includes/CgiEnvironment.hpp"
#include <limits.h>
#include <unistd.h>
#include <sstream>
#include <cctype>

std::string CgiEnvironment::lower(const std::string &value)
{
    std::string result = value;

    for (std::size_t i = 0; i < result.size(); ++i)
    {
        result[i] = std::tolower(static_cast<unsigned char>(result[i]));
    }
    return result;
}

std::string CgiEnvironment::toCgiHeaderName(const std::string &lowername)
{
    std::string header = "HTTP_";

    for (std::size_t i = 0; i < lowername.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(lowername[i]);
        if (c == '-')
            header += '_';
        else
            header += static_cast<char>(std::toupper(c));
    }

    return header;
}

// transformer les informations de la requête HTTP en variables d'environnement utilisables par le script CGI
std::vector<std::string> CgiEnvironment::buildEnvironment(const HttpRequest &request, 
                                        const Router::Result &route, 
                                        const std::string &scriptPath)
{
    std::vector<std::string> env;
    std::ostringstream contentLength;
    std::ostringstream serverPort;

    contentLength << request.getBody().size();
    serverPort << route.serverPort;

    // Protocole et methode
    env.push_back("GATEWAY_INTERFACE=CGI/1.1");
    env.push_back("SERVER_PROTOCOL=" + request.getVersion());
    env.push_back("SERVER_PORT=" + serverPort.str());
    env.push_back("REQUEST_METHOD=" + request.getMethod());
    env.push_back("REQUEST_URI=" + request.getUri());
    env.push_back("QUERY_STRING=" + route.queryString);

    // corps de la requete
    env.push_back("CONTENT_TYPE=" + request.getHeader("content-type"));
    env.push_back("CONTENT_LENGTH=" + contentLength.str());

    // chemins du script
    env.push_back("SCRIPT_FILENAME=" + scriptPath);

    std::string scriptName = route.scriptName;
    if (scriptName.empty())
    {
        std::size_t qPos = request.getUri().find('?');
        scriptName = (qPos == std::string::npos) ? request.getUri() : request.getUri().substr(0, qPos);
        //scriptName = request.getUri().substr(0, request.getUri().find('?'));
    }
    env.push_back("SCRIPT_NAME=" + scriptName);
    env.push_back("PATH_INFO=" + route.pathInfo);

    env.push_back("REDIRECT_STATUS=200");

    // conversion des entetes HTTP en HTTP_*
    const std::map<std::string, std::string> &headers = request.getHeaders();
    std::map<std::string, std::string>::const_iterator it;
    for (it = headers.begin(); it != headers.end(); ++it)
    {
        std::string name = lower(it->first);

        if (name == "content-type"
            || name == "content-length"
            || name == "connection"
            || name == "transfer-encoding"
            || name == "keep-alive"
            || name == "upgrade"
            || name == "trailer"
            || name == "te"
            || name == "proxy-connection"
            || name == "proxy")
        {
            continue;
        }

        env.push_back(toCgiHeaderName(name) + "=" + it->second);
    }

    return env;
}

// Conversion pour execve
// execve attend un char** termine' par un pointeur nul (char *const envp[])
// et non d'un std::vector<std::string>
std::vector<char *> CgiEnvironment::toCharArray(const std::vector<std::string> &values)
{
    std::vector<char *> result;

    for (std::size_t i = 0; i < values.size(); ++i)
        result.push_back(const_cast<char *>(values[i].c_str()));
    result.push_back(NULL);

    return result;
}