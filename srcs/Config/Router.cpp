/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Router.cpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: clwenhaj <clwenhaj@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/26 02:14:21 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/12/10 13:07:47 by clwenhaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <algorithm>
#include <cstdlib>
#include <unistd.h>
#include <cctype>
#include <sys/stat.h>
#include <map>
#include <cerrno>
#include "../../includes/utils.hpp"
#include "../../includes/Router.hpp"

Router::Router(std::vector<ServerConfig> const& servers): _servers(servers) {
    for (std::vector<ServerConfig>::const_iterator it = _servers.begin();
            it != _servers.end(); it++) {
        LocationConfig  location;
        location.path = "/";
        location.root = it->root;
        location.index = it->index;
        location.autoIndex = it->autoIndex;
        location.maxBodySize = it->maxBodySize;
        location.allowMethods.push_back(LocationConfig::GET);
        _defaultLocations.push_back(location);
    }
}

Router::~Router(void) {}

Router::Router(const Router& other): _servers(other._servers),
    _defaultLocations(other._defaultLocations) {
}

Router& Router::operator=(const Router& other) {
    if (this != &other) {
        _servers = other._servers;
        _defaultLocations = other._defaultLocations;
    }
    return (*this);
}

std::string Router::_stripPort(const std::string& host) {
    std::string::size_type colon = host.find(':');
    if (colon  != std::string::npos)
        return (host.substr(0, colon));
    return (host);
}

int Router::_serverChoice(Router::MiniRequest const& request) const {
    size_t      i = 0;
    std::string host = _stripPort(request.host);
    int         firstcandidate = -1;

    host = toLower(host);
    while (i < _servers.size()) {
        size_t  j = 0;
        while (j < _servers[i].listens.size()) {

            if ((_servers[i].listens[j].first == "0.0.0.0"
                        || _servers[i].listens[j].first
                        == request.listenSocket.first)
                        && _servers[i].listens[j].second
                        == request.listenSocket.second) {
                if (firstcandidate == -1)
                    firstcandidate = static_cast<int>(i);
                if (std::find(_servers[i].serverNames.begin(),
                            _servers[i].serverNames.end(), host)
                        != _servers[i].serverNames.end())
                    return (static_cast<int>(i));
            }
            j++;
        }
        i++;
    }

    return (firstcandidate);
}

std::string Router::_decodeXX(const std::string& str) {
    if (str.size() < 2)
        return "";
    if (!std::isxdigit(static_cast<unsigned char>(str[0]))
                    || !std::isxdigit(static_cast<unsigned char>(str[1])))
        return ("");
    if (str[0] == '0' && str[1] == '0')
        return ("");
    std::string result(1,
            static_cast<char>(std::strtol(str.substr(0, 2).c_str(), NULL, 16)));
    return (result);
}

bool    Router::_manageQueue(const std::string& sub,
        std::deque<std::string>& que) {
    if (sub == ".." && !que.empty())
        que.pop_back();
    else if (sub == ".." && que.empty())
        return (false);
    else if (sub != ".." && sub != "" && sub != ".")
        que.push_back(sub);
    return (true);
}

bool    Router::_cleanURI(Result& result, MiniRequest const& request,
        std::string& cleanPath) const {
    if (request.uri.empty() || request.uri[0] != '/')
        return (false);
    std::string::size_type  tag = request.uri.find("?");

    std::string uri = request.uri;
    if (tag != std::string::npos) {
        uri = request.uri.substr(0, tag);
        result.queryString = request.uri.substr(tag + 1);
    }

    size_t  i = 0;
    while (i < uri.size()) {
        if (uri[i] != '%') {
            cleanPath += uri[i];
            i++;
        }
        else {
            std::string code = _decodeXX(uri.substr(i + 1, 2));
            if (code.empty())
                return (false);
            cleanPath += code;
            i += 3;
        }
    }

    std::string             path_ = cleanPath;
    std::deque<std::string> que;
    std::string::size_type  slash = cleanPath.find("/");
    std::string             sub = cleanPath.substr(0, slash);
    while (slash != std::string::npos) {
        if (!_manageQueue(sub, que))
            return (false);
        cleanPath = cleanPath.substr(slash + 1);
        slash = cleanPath.find("/");
        sub = cleanPath.substr(0, slash);
    }

    if (!_manageQueue(sub, que))
        return (false);
    cleanPath = "";
    while (!que.empty()) {
        cleanPath += "/" + que.front();
        que.pop_front();
    }
    size_t  len = path_.size();
    if (path_[len - 1] == '/'
            || (len >= 2 && path_[len - 1] == '.' && path_[len - 2] == '/')
            || (len >= 3 && path_[len - 1] == '.' && path_[len - 2] == '.'
                && path_[len - 3] == '/'))
        cleanPath += "/";

    return (true);
}

bool    Router::_matchPrefix(const std::string& path_,
        const std::string& prefix) {
    if (path_.compare(0, prefix.size(), prefix) != 0)
        return (false);
    else if (path_.size() == prefix.size() || prefix[prefix.size() - 1] == '/'
            || path_[prefix.size()] == '/')
        return (true);
    else
        return (false);
}

const LocationConfig*   Router::_locationChoice(int indexServer,
        std::string const& path_) const {
    const LocationConfig*  locationChoice = NULL;

    for (std::vector<LocationConfig>::const_iterator it =
            _servers[indexServer].locations.begin();
            it != _servers[indexServer].locations.end(); it++)
        if (_matchPrefix(path_, it->path) && (locationChoice == NULL
                    ||it->path.size() > locationChoice->path.size()))
            locationChoice = &*it;
    return (locationChoice != NULL ? locationChoice
            : &_defaultLocations[indexServer]);
}

bool    Router::_verifyRules(MiniRequest const& request, Result &result) const {
    if (result.location->redirect.first != 0) {
        result.action = REDIRECTION;
        result.statusCode = result.location->redirect.first;
        result.redirUrl = result.location->redirect.second;
        return (false);
    }
    LocationConfig::Method method =
        LocationConfig::convertStrToMethod(request.method);
    if (method == LocationConfig::NONE) {
        result.statusCode = 501;
        result.action = ACT_ERROR;
        return (false);
    }
    if (std::find(result.location->allowMethods.begin(),
                result.location->allowMethods.end(), method)
            == result.location->allowMethods.end()) {
        result.statusCode = 405;
        result.action = ACT_ERROR;
        result.allowMethods = result.location->allowMethods;
        return (false);
    }

    if (result.location->maxBodySize != 0
            && (request.contentLengthSet && request.contentLength
                > result.location->maxBodySize)){
        result.statusCode = 413;
        result.action = ACT_ERROR;
        return (false);
    }

    return (true);
}

std::string Router::_buildPath(const LocationConfig* location,
        std::string const& path_) const {
    std::string diskPath = path_.substr(location->path.size());
    if (!diskPath.empty() && location->root[location->root.size() - 1]
            != '/' && diskPath[0] != '/')
        diskPath = location->root + "/" + diskPath;
    else if (!diskPath.empty() && location->root[location->root.size() - 1]
            == '/' && diskPath[0] == '/')
        diskPath = location->root + diskPath.substr(1);
    else
        diskPath = location->root + diskPath;
    if (diskPath[diskPath.size() - 1] == '/')
        diskPath = diskPath.substr(0, diskPath.size() - 1);
    return (diskPath);
}

std::string Router::_extensionFile(const std::string& path) {
    std::string::size_type  ext = path.find_last_of('.');

    if (ext == std::string::npos ||
            path.substr(ext).find('/') != std::string::npos)
        return ("");
    return (path.substr(ext));
}

void    Router::_handleFile(const std::string& method, Result& result) {
    struct  stat buf;
    LocationConfig::Method eMethod = LocationConfig::convertStrToMethod(method);

    if (stat(result.filePath.c_str(), &buf) != 0 || !S_ISREG(buf.st_mode)) {
        result.statusCode = 403;
        result.action = ACT_ERROR;
        return ;
    }

    if (eMethod == LocationConfig::DELETE_) {
        std::string::size_type  slash = result.filePath.find_last_of('/');
        std::string             parent = (slash == std::string::npos)
            ? "." : result.filePath.substr(0, slash);
        if (access(parent.c_str(), W_OK | X_OK) == 0) {
            result.statusCode = 204;
            result.action = ACT_DELETE;
        } else {
            result.statusCode = 403;
            result.action = ACT_ERROR;
        }
        return ;
    }

    std::map<std::string, std::string>::const_iterator it =
        result.location->cgis.find(_extensionFile(result.filePath));
    
    if (it != result.location->cgis.end()) 
    {
        int permissions = R_OK;

        if (it->second == "direct")
            permissions = X_OK;

        if (access(result.filePath.c_str(), permissions) != 0) 
        {
            result.statusCode = 403;
            result.action = ACT_ERROR;
        } 
        else if (it->second != "direct"
                && access(it->second.c_str(), X_OK) != 0) 
        {
            result.statusCode = 500;
            result.action = ACT_ERROR;
        } 
        else 
        {
            result.statusCode = 200;
            result.action = CGI;
            result.cgiInterpreter = it->second;
        }
        return ;
    }

    if (eMethod == LocationConfig::GET) {
        if (access(result.filePath.c_str(), R_OK) == 0) {
            result.statusCode = 200;
            result.action = STATICFILE;
        } else {
            result.statusCode = 403;
            result.action = ACT_ERROR;
        }
        return ;
    }

    result.statusCode = 403;
    result.allowMethods = result.location->allowMethods;
    result.action = ACT_ERROR;
}

bool Router::_resolveCgiPath(
    const std::string &cleanPath,
    Result &result) const
{
    if (result.location->cgis.empty())
        return false;

    std::size_t pos = cleanPath.size();

    while (pos > result.location->path.size())
    {
        std::string scriptName = cleanPath.substr(0, pos);

        std::string extension = _extensionFile(scriptName);

        if (result.location->cgis.find(extension)
            != result.location->cgis.end())
        {
            std::string filePath =
                _buildPath(result.location, scriptName);

            struct stat buf;

            if (stat(filePath.c_str(), &buf) == 0
                && S_ISREG(buf.st_mode))
            {
                result.filePath = filePath;
                result.scriptName = scriptName;
                result.pathInfo = cleanPath.substr(pos);

                return true;
            }
        }

        pos = cleanPath.rfind('/', pos - 1);

        if (pos == std::string::npos)
            break;
    }

    return false;
}

void    Router::_selectAction(std::string const& method,
        std::string const& cleanPath,
        Result& result) const {
    
    struct  stat buf;
    bool    exists = stat(result.filePath.c_str(), &buf) == 0;
    
    bool isCgiScript = exists && S_ISREG(buf.st_mode)
        && result.location->cgis.find(_extensionFile(result.filePath))
        != result.location->cgis.end();
        
    LocationConfig::Method eMethod = LocationConfig::convertStrToMethod(method);

    if (eMethod == LocationConfig::POST && !result.location->uploadDir.empty()) 
    {
        if (!isCgiScript) {
            if (stat(result.location->uploadDir.c_str(), &buf) != 0
                    || !S_ISDIR(buf.st_mode)
                    || access(result.location->uploadDir.c_str(), W_OK) != 0) {
                result.statusCode = 500;
                result.action = ACT_ERROR;
            } else {
                result.statusCode = 200;
                result.action = UPLOAD;
                result.uploadDir = result.location->uploadDir;
            }
            return ;
        }
    } else if (eMethod == LocationConfig::POST && !(exists
                && S_ISDIR(buf.st_mode))
            && result.location->cgis.find(_extensionFile(result.filePath))
            == result.location->cgis.end()) {
        
        result.statusCode = 403;
        result.action = ACT_ERROR;
        return ;
    }

    if (stat(result.filePath.c_str(), &buf) != 0) {
        switch (errno) {
            case ENOENT:
            case ENOTDIR:
                result.statusCode = 404;
                break;
            case EACCES:
                result.statusCode = 403;
                break;
            default:
                result.statusCode = 500;
                break;
        }
        result.action = ACT_ERROR;
    } else {
        if (S_ISDIR(buf.st_mode)) {
            if (cleanPath[cleanPath.size() -   1] != '/') {
                result.statusCode = 301;
                result.action = REDIRECTION;
                result.redirUrl = cleanPath + "/";
                if (!result.queryString.empty())
                    result.redirUrl += "?" + result.queryString;
                return ;
            } else {
                bool        found = false;
                if (eMethod == LocationConfig::DELETE_) {
                    result.statusCode = 403;
                    result.action = ACT_ERROR;
                    return ;
                }
                for (std::vector<std::string>::const_iterator it
                    = result.location->index.begin();
                    it != result.location->index.end(); it++) {
                    std::string candidate = result.filePath + "/" + *it;
                    if (stat(candidate.c_str(), &buf) == 0
                            && S_ISREG(buf.st_mode)) {
                        result.filePath = candidate;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    if (result.location->autoIndex
                        && eMethod == LocationConfig::GET) {
                        result.action = AUTOINDEX;
                        result.statusCode = 200;
                    } else {
                        result.statusCode = 403;
                        result.action = ACT_ERROR;
                    }
                    return ;
                }
            }
        }
        _handleFile(method, result);
    }
}

std::string Router::errorPagePath(ServerConfig const& server,
        int code) const {
    std::map<int, std::string>::const_iterator it =
        server.errorPages.find(code);
    if (it == server.errorPages.end() || it->second.empty())
        return ("");
    std::string uri = (it->second[0] == '/') ? it->second : "/" + it->second;

    // L'URI de error_page est résolue comme une requête : même choix de
    // location et même chemin. Le root hérite déjà du server au parsing,
    // mais il peut n'exister que dans une location (ex: rodrigue.conf).
    int index = -1;
    for (size_t i = 0; i < _servers.size() && index == -1; i++)
        if (&_servers[i] == &server)
            index = static_cast<int>(i);
    if (index == -1)
        return ("");
    const LocationConfig* location = _locationChoice(index, uri);
    if (location->root.empty())
        return ("");
    std::string errorPath = _buildPath(location, uri);

    struct stat buf;
    return ((stat(errorPath.c_str(), &buf) == 0 && S_ISREG(buf.st_mode)
            && access(errorPath.c_str(), R_OK) == 0) ? errorPath : "");
}

Router::Result Router::route(MiniRequest const& request) const
{
    Router::Result result;
    std::string cleanPath;

    int index = _serverChoice(request);

    if (index == -1)
        return (Result(ACT_ERROR, 500, NULL));

    result.server = &_servers[index];

    result.serverPort = request.listenSocket.second;

    if (!_cleanURI(result, request, cleanPath))
    {
        result.action = ACT_ERROR;
        result.statusCode = 400;
        return (result);
    }

    result.location = _locationChoice(index, cleanPath);
    result.maxBodySize = result.location->maxBodySize;

    if (!_verifyRules(request, result))
        return (result);

    if (result.location->root.empty())
        return (Result(ACT_ERROR, 500, &_servers[index]));

    result.filePath = _buildPath(result.location, cleanPath);

    if ((request.method == "GET" || request.method == "POST")
        && _resolveCgiPath(cleanPath, result))
    {
        _handleFile(request.method, result);
        return result;
    }

    _selectAction(request.method, cleanPath, result);

    return result;
}
