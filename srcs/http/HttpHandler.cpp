
#include "HttpHandler.hpp"
#include <fstream>
#include <sstream>
#include <cerrno>
#include <cstdio>
#include <algorithm>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <cctype>

HttpHandler::HttpHandler(const ServerConfig &config)
    : _config(config)
{
}

HttpHandler::~HttpHandler()
{
}

const LocationConfig *HttpHandler::findLocation(
    const std::string &path) const
{
    const LocationConfig *best = NULL;

    for (size_t i = 0; i < _config.locations.size(); i++)
    {
        const LocationConfig &loc = _config.locations[i];
        const std::string &prefix = loc.path;

        if (path.compare(0, prefix.size(), prefix) != 0)
            continue;

        if (prefix != "/" && path.size() > prefix.size()
            && path[prefix.size()] != '/')
            continue;

        if (!best || prefix.size() > best->path.size())
            best = &loc;
    }

    return best;
}

std::string HttpHandler::contentType(
    const std::string &path) const
{
    size_t pos = path.rfind('.');

    if (pos == std::string::npos)
        return "application/octet-stream";

    std::string ext = path.substr(pos);

    if (ext == ".html" || ext == ".htm")
        return "text/html";
    if (ext == ".css")
        return "text/css";
    if (ext == ".js")
        return "application/javascript";
    if (ext == ".png")
        return "image/png";
    if (ext == ".jpg" || ext == ".jpeg")
        return "image/jpeg";
    if (ext == ".ico")
        return "image/x-icon";
    if (ext == ".txt")
        return "text/plain";

    return "application/octet-stream";
}

HttpResponse HttpHandler::errorResponse(int code) const
{
    HttpResponse response;
    response.setStatusCode(code);

    std::map<int, std::string>::const_iterator it =
        _config.errorPages.find(code);

    if (it == _config.errorPages.end())
        return response;

    std::string filename = _config.root;

    if (filename.empty())
    {
        const LocationConfig *loc = findLocation("/");

        if (loc)
            filename = loc->root;
    }

    if (filename.empty())
        return response;

    if (filename[filename.size() - 1] == '/' &&
        !it->second.empty() && it->second[0] == '/')
        filename.erase(filename.size() - 1);

    filename += it->second;

    std::ifstream file(filename.c_str(), std::ios::binary);

    if (!file)
        return response;

    std::ostringstream buffer;
    buffer << file.rdbuf();

    if (file.bad())
        return response;

    response.setBody(buffer.str());
    response.setHeader("Content-Type", "text/html");

    return response;
}


static std::string escapeHtml(const std::string &value)
{
    std::string result;
    for (size_t i = 0; i < value.size(); ++i)
    {
        if (value[i] == '&') result += "&amp;";
        else if (value[i] == '<') result += "&lt;";
        else if (value[i] == '>') result += "&gt;";
        else if (value[i] == '"') result += "&quot;";
        else if (value[i] == '\'') result += "&#39;";
        else result += value[i];
    }
    return result;
}

static std::string encodeUrlComponent(const std::string &value)
{
    const char *hex = "0123456789ABCDEF";
    std::string result;
    for (size_t i = 0; i < value.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(value[i]);
        if (std::isalnum(c) && c < 128)
            result += static_cast<char>(c);
        else if (c == '-' || c == '_' || c == '.' || c == '~')
            result += static_cast<char>(c);
        else
        {
            result += '%';
            result += hex[c >> 4];
            result += hex[c & 15];
        }
    }
    return result;
}

HttpResponse HttpHandler::directoryListing(const std::string &directory,
                                            const std::string &uri) const
{
    DIR *dir = opendir(directory.c_str());
    if (!dir)
        return errorResponse(errno == EACCES ? 403 : 500);

    std::ostringstream html;
    html << "<!DOCTYPE html><html lang=\"fr\"><head>"
         << "<meta charset=\"UTF-8\"><title>Index of "
         << escapeHtml(uri) << "</title>"
         << "<style>body{font-family:Arial,sans-serif;max-width:760px;"
         << "margin:60px auto;padding:0 20px;background:#f4f7fb;"
         << "color:#1e293b}h1{color:#2563eb}li{margin:12px 0}"
         << "a{color:#2563eb;text-decoration:none}a:hover{text-decoration:underline}"
         << "</style></head><body><h1>Index of " << escapeHtml(uri)
         << "</h1><hr><ul>";

    std::string base = uri;
    if (base.empty() || base[base.size() - 1] != '/')
        base += '/';

    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL)
    {
        std::string name = entry->d_name;
        if (name == "." || name == "..")
            continue;
        std::string diskPath = directory + "/" + name;
        struct stat info;
        if (lstat(diskPath.c_str(), &info) != 0 || S_ISLNK(info.st_mode))
            continue;
        bool isDirectory = S_ISDIR(info.st_mode);
        html << "<li><a href=\"" << escapeHtml(base)
             << encodeUrlComponent(name) << (isDirectory ? "/" : "")
             << "\">" << escapeHtml(name)
             << (isDirectory ? "/" : "") << "</a></li>";
    }
    closedir(dir);
    html << "</ul><hr><p>Projet Webserv - Ecole 42</p></body></html>";

    HttpResponse response;
    response.setStatusCode(200);
    response.setHeader("Content-Type", "text/html; charset=UTF-8");
    response.setBody(html.str());
    return response;
}

HttpResponse HttpHandler::handleRequest(
    const HttpRequest &request) const
{
    std::string method = request.getMethod();
    std::string path = request.getUri();

    size_t query = path.find('?');
    if (query != std::string::npos)
        path.erase(query);

    if (path.empty() || path[0] != '/')
        return errorResponse(400);

    // Protection provisoire des chemins
    if (path.find('%') != std::string::npos ||
        path.find('\\') != std::string::npos ||
        path.find("//") != std::string::npos ||
        path == "/.." ||
        path.find("/../") != std::string::npos ||
        path.find("/./") != std::string::npos ||
        (path.size() >= 3 &&
         path.substr(path.size() - 3) == "/..") ||
        (path.size() >= 2 &&
         path.substr(path.size() - 2) == "/."))
        return errorResponse(403);

    const LocationConfig *loc = findLocation(path);

    if (!loc)
        return errorResponse(404);

    // Redirection HTTP
    if (loc->redirect.first >= 300 &&
        loc->redirect.first <= 399 &&
        !loc->redirect.second.empty())
    {
        HttpResponse response;

        response.setStatusCode(loc->redirect.first);
        response.setHeader("Location", loc->redirect.second);

        return response;
    }

    LocationConfig::Method requested =
        LocationConfig::convertStrToMethod(method);

    if (requested == LocationConfig::NONE)
        return errorResponse(501);

    if (std::find(loc->allowMethods.begin(),
                  loc->allowMethods.end(), requested)
        == loc->allowMethods.end())
    {
        HttpResponse response = errorResponse(405);
        std::string allow;

        for (size_t i = 0; i < loc->allowMethods.size(); i++)
        {
            if (!allow.empty())
                allow += ", ";

            if (loc->allowMethods[i] == LocationConfig::GET)
                allow += "GET";
            else if (loc->allowMethods[i] == LocationConfig::POST)
                allow += "POST";
            else if (loc->allowMethods[i] == LocationConfig::DELETE_)
                allow += "DELETE";
        }

        response.setHeader("Allow", allow);
        return response;
    }

    // La racine de la location remplace son prefixe URL.
    std::string relative = path.substr(loc->path.size());
    std::string root = loc->root;

    if (root.empty())
        root = _config.root;

    if (root.empty())
        return errorResponse(500);

    if (root[root.size() - 1] == '/')
        root.erase(root.size() - 1);

    if (!relative.empty() && relative[0] != '/')
        relative = "/" + relative;

    std::string filename = root + relative;

    if (method == "DELETE")
    {
        struct stat info;

        if (lstat(filename.c_str(), &info) != 0)
            return errorResponse(errno == ENOENT ? 404 : 403);

        if (!S_ISREG(info.st_mode))
            return errorResponse(403);

        if (std::remove(filename.c_str()) != 0)
            return errorResponse(403);

        return errorResponse(204);
    }

    if (method == "POST")
    {
        if (relative.empty() || relative == "/")
            return errorResponse(403);

        int fd = open(filename.c_str(),
                      O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW,
                      0644);

        if (fd < 0)
        {
            if (errno == EEXIST)
                return errorResponse(409);
            if (errno == ENOENT)
                return errorResponse(404);
            return errorResponse(403);
        }

        const std::string &body = request.getBody();
        size_t written = 0;
        bool failed = false;

        while (written < body.size())
        {
            ssize_t count = write(fd, body.data() + written,
                                  body.size() - written);

            if (count < 0 && errno == EINTR)
                continue;

            if (count <= 0)
            {
                failed = true;
                break;
            }

            written += static_cast<size_t>(count);
        }

        if (close(fd) != 0)
            failed = true;

        if (failed)
        {
            std::remove(filename.c_str());
            return errorResponse(500);
        }

        return errorResponse(201);
    }

    // GET : fichier ordinaire ou repertoire
    struct stat info;
    if (stat(filename.c_str(), &info) != 0)
        return errorResponse(errno == ENOENT ? 404 : 403);

    if (S_ISDIR(info.st_mode))
    {
        bool found = false;
        for (size_t i = 0; i < loc->index.size(); ++i)
        {
            std::string candidate = filename + "/" + loc->index[i];
            struct stat indexInfo;
            if (stat(candidate.c_str(), &indexInfo) != 0)
                continue;
            if (!S_ISREG(indexInfo.st_mode))
                continue;
            std::ifstream indexFile(candidate.c_str(), std::ios::binary);
            if (!indexFile)
                continue;
            filename = candidate;
            found = true;
            break;
        }
        if (!found)
        {
            if (loc->autoIndex)
                return directoryListing(filename, path);
            return errorResponse(403);
        }
    }
    else if (!S_ISREG(info.st_mode))
        return errorResponse(403);

    std::ifstream file(filename.c_str(), std::ios::binary);

    if (!file)
        return errorResponse(403);

    std::ostringstream buffer;
    buffer << file.rdbuf();

    if (file.bad())
        return errorResponse(500);

    HttpResponse response;
    response.setStatusCode(200);
    response.setBody(buffer.str());
    response.setHeader("Content-Type", contentType(filename));

    return response;
}
