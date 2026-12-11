
#include "../../includes/HttpHandler.hpp"
#include <fstream>
#include <sstream>
#include <cerrno>
#include <cstdio>
#include <ctime>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <cctype>

HttpHandler::HttpHandler(const Router &router)
    : _router(router)
{
}

HttpHandler::~HttpHandler()
{
}

// Point d'entrée : exécute la décision prise par le Router.
HttpResponse HttpHandler::handle(const HttpRequest &request, const Router::Result &route) const
{
    switch (route.action)
    {
        case Router::STATICFILE:
            return serveFile(route);
        case Router::AUTOINDEX:
        {
            std::string uri = request.getUri();
            size_t query = uri.find('?');
            if (query != std::string::npos)
                uri.erase(query);
            return directoryListing(route, uri);
        }
        case Router::UPLOAD:
            return uploadFile(request, route);
        case Router::ACT_DELETE:
            return deleteFile(route);
        case Router::REDIRECTION:
            return redirect(route);
        case Router::CGI:
            return errorResponse(route.server, 501, &route);
            // garde-fou 501
            // si HttpHandler::handle est appele par erreur alors que
            // route.action == Router::CGI (exple: requete pas ete interceptee en amont vers client.startCgi(...))
            // renvoie 501 Not Implemented plutot que de planter 
            // ou de renvoyer une réponse vide
        case Router::ACT_ERROR: // EUH ???
        default:
            return errorResponse(route.server, route.statusCode, &route);
    }
}

std::string HttpHandler::contentType(const std::string &path) const
{
    size_t pos = path.rfind('.');

    if (pos == std::string::npos || path.find('/', pos) != std::string::npos)
        return "application/octet-stream";

    std::string ext = path.substr(pos);
    for (size_t i = 0; i < ext.size(); ++i)
        ext[i] = std::tolower(static_cast<unsigned char>(ext[i]));

    if (ext == ".html" || ext == ".htm")
        return "text/html";
    if (ext == ".css")
        return "text/css";
    if (ext == ".js")
        return "application/javascript";
    if (ext == ".json")
        return "application/json";
    if (ext == ".png")
        return "image/png";
    if (ext == ".jpg" || ext == ".jpeg")
        return "image/jpeg";
    if (ext == ".gif")
        return "image/gif";
    if (ext == ".svg")
        return "image/svg+xml";
    if (ext == ".ico")
        return "image/x-icon";
    if (ext == ".pdf")
        return "application/pdf";
    if (ext == ".txt")
        return "text/plain";

    return "application/octet-stream";
}

static std::string methodsToString(const std::vector<LocationConfig::Method> &methods)
{
    std::string allow;

    for (size_t i = 0; i < methods.size(); ++i)
    {
        if (!allow.empty())
            allow += ", ";
        if (methods[i] == LocationConfig::GET)
            allow += "GET";
        else if (methods[i] == LocationConfig::POST)
            allow += "POST";
        else if (methods[i] == LocationConfig::DELETE_)
            allow += "DELETE";
    }
    return allow;
}

// Réponse d'erreur : page error_page du server si elle existe,
// sinon une page HTML minimale. Ajoute Allow sur un 405.
HttpResponse HttpHandler::errorResponse(const ServerConfig *server, int code, const Router::Result *route) const
{
    HttpResponse response;
    response.setStatusCode(code);

    if (code == 405 && route && !route->allowMethods.empty())
        response.setHeader("Allow", methodsToString(route->allowMethods));

    std::string path;
    if (server)
        path = _router.errorPagePath(*server, code);

    if (!path.empty())
    {
        std::ifstream file(path.c_str(), std::ios::binary);
        std::ostringstream buffer;

        buffer << file.rdbuf();
        if (file && !file.bad())
        {
            response.setHeader("Content-Type", "text/html");
            response.setBody(buffer.str());
            return response;
        }
    }

    std::ostringstream body;
    body << "<!DOCTYPE html><html><head><title>"   << code
         << "</title></head><body><h1>HTTP Error " << code
         << "</h1></body></html>";
    response.setHeader("Content-Type", "text/html");
    response.setBody(body.str());
    return response;
}

HttpResponse HttpHandler::serveFile(const Router::Result &route) const
{
    std::ifstream file(route.filePath.c_str(), std::ios::binary);

    if (!file)
        return errorResponse(route.server, 403);

    std::ostringstream buffer;
    buffer << file.rdbuf();

    if (file.bad())
        return errorResponse(route.server, 500);

    HttpResponse response;
    response.setStatusCode(200);
    response.setBody(buffer.str());
    response.setHeader("Content-Type", contentType(route.filePath));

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

HttpResponse HttpHandler::directoryListing(const Router::Result &route, const std::string &uri) const
{
    const std::string &directory = route.filePath;
    DIR *dir = opendir(directory.c_str());
    if (!dir)
        return errorResponse(route.server, errno == EACCES ? 403 : 500);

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

// Nom du fichier à créer : dernier segment de l'URI s'il désigne un nom,
// sinon un nom généré (POST sur le dossier lui-même).
static std::string uploadName(const std::string &filePath)
{
    struct stat info;
    std::string name;
    size_t slash = filePath.find_last_of('/');

    if (slash == std::string::npos)
        name = filePath;
    else
        name = filePath.substr(slash + 1);

    if (name.empty() || name == "." || name == ".." || (stat(filePath.c_str(), &info) == 0 && S_ISDIR(info.st_mode)))
    {
        static unsigned long counter = 0;
        std::ostringstream generated;
        generated << "upload_" << std::time(NULL) << "_" << counter++;
        name = generated.str();
    }
    return name;
}

// empêcher de sortir du dossier d'upload
static bool validUploadName(const std::string &name)
{
    if (name.empty() || name == "." || name == "..")
        return false;

    for (size_t i = 0; i < name.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(name[i]);

        if (c == '/' || c == '\\' || c < 32 || c == 127)
            return false;
    }

    return true;
}

// supprimer les espaces et les tabulations situés aux extrémités d'une chaîne
static std::string trimMultipart(const std::string &value)
{
    size_t start = value.find_first_not_of(" \t");

    if (start == std::string::npos)
        return "";

    size_t end = value.find_last_not_of(" \t");

    return value.substr(start, end - start + 1);
}

// extraire un paramètre présent dans un en-tête,  boundary ou filename.
static std::string getMultipartParameter(const std::string &header, const std::string &key)
{
    size_t pos = header.find(';');

    while (pos != std::string::npos)
    {
        ++pos;

        size_t end = pos;
        bool quoted = false;

        while (end < header.size())
        {
            if (header[end] == '"')
                quoted = !quoted;

            if (header[end] == ';' && !quoted)
                break;

            ++end;
        }

        if (quoted)
            return "";

        std::string parameter = trimMultipart(header.substr(pos, end - pos));

        size_t equal = parameter.find('=');

        if (equal != std::string::npos)
        {
            std::string name = trimMultipart(parameter.substr(0, equal));

            if (name == key)
            {
                std::string value = trimMultipart(parameter.substr(equal + 1));

                if (value.size() >= 2 && value[0] == '"' && value[value.size() - 1] == '"')
                    value = value.substr(1, value.size() - 2);

                return value;
            }
        }

        if (end == header.size())
            break;

        pos = end;
    }

    return "";
}

// Récupérer la boundary depuis le header Content-Type.
// Extraire le nom du fichier depuis Content-Disposition.
// Extraire uniquement les données binaires du fichier.
static bool parseMultipart(const HttpRequest &request, std::string &filename, std::string &content)
{
    std::string boundary = getMultipartParameter(request.getHeader("content-type"), "boundary");

    if (boundary.empty() || boundary.size() > 70 || boundary.find_first_of("\r\n") != std::string::npos || boundary.find('\0') != std::string::npos)
        return false;

    const std::string &body = request.getBody();
    std::string delimiter = "--" + boundary;
    std::string separator = "\r\n" + delimiter;

    if (body.compare(0, delimiter.size() + 2, delimiter + "\r\n") != 0)
        return false;

    size_t position = delimiter.size() + 2;
    bool found = false;

    while (position < body.size())
    {
        size_t headersEnd = body.find("\r\n\r\n", position);

        if (headersEnd == std::string::npos)
            return false;

        std::string headers = body.substr(position, headersEnd - position);

        std::istringstream stream(headers);
        std::string line;
        std::string name;

        while (std::getline(stream, line))
        {
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.erase(line.size() - 1);

            size_t colon = line.find(':');

            if (colon == std::string::npos)
                return false;

            std::string key = trimMultipart(line.substr(0, colon));

            for (size_t i = 0; i < key.size(); ++i)
                key[i] = std::tolower(static_cast<unsigned char>(key[i]));

            if (key == "content-disposition")
                name = getMultipartParameter(line.substr(colon + 1), "filename");
        }

        size_t contentStart = headersEnd + 4;
        size_t contentEnd = body.find(separator, contentStart);

        while (contentEnd != std::string::npos)
        {
            size_t next = contentEnd + separator.size();

            if (body.compare(next, 2, "\r\n") == 0
                || (body.compare(next, 2, "--") == 0 && (next + 2 == body.size()
                || body.compare(next + 2, 2, "\r\n") == 0)))
                break;

            contentEnd = body.find(separator, contentEnd + 1);
        }

        if (contentEnd == std::string::npos)
            return false;

        if (!name.empty())
        {
            if (found || !validUploadName(name))
                return false;

            filename = name;
            content = body.substr(contentStart, contentEnd - contentStart);

            found = true;
        }

        position = contentEnd + separator.size();

        if (body.compare(position, 2, "--") == 0)
            return found;

        position += 2;
    }

    return false;
}

// Écrit le body brut dans upload_dir.
HttpResponse HttpHandler::uploadFile(const HttpRequest &request, const Router::Result &route) const
{
    std::string name;
    std::string multipartContent;

    const std::string *body = &request.getBody();

    std::string type = request.getHeader("content-type");

    size_t semicolon = type.find(';');
    type = trimMultipart(type.substr(0, semicolon));

    for (size_t i = 0; i < type.size(); ++i)
        type[i] = std::tolower(static_cast<unsigned char>(type[i]));

    if (type == "multipart/form-data")
    {
        if (!parseMultipart(request, name, multipartContent))
            return errorResponse(route.server, 400);

        body = &multipartContent;
    }
    else
        name = uploadName(route.filePath);

    std::string filename = route.uploadDir;

    if (filename.empty() || filename[filename.size() - 1] != '/')
        filename += "/";
    filename += name;

    int fd = open(filename.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0644);

    if (fd < 0)
    {
        if (errno == EEXIST)
            return errorResponse(route.server, 409);
        if (errno == EACCES)
            return errorResponse(route.server, 403);
        return errorResponse(route.server, 500);
    }

    size_t written = 0;
    bool failed = false;

    while (written < body->size())
    {
        ssize_t count = write(fd, body->data() + written, body->size() - written);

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
        return errorResponse(route.server, 500);
    }

    HttpResponse response;
    response.setStatusCode(201);
    response.setHeader("Content-Type", "text/html");
    response.setBody("<!DOCTYPE html><html><body><h1>201 Created</h1><p>"
                     + escapeHtml(name) + "</p></body></html>");
    return response;
}

HttpResponse HttpHandler::deleteFile(const Router::Result &route) const
{
    if (std::remove(route.filePath.c_str()) != 0)
        return errorResponse(route.server, errno == ENOENT ? 404 : 403);

    HttpResponse response;
    response.setStatusCode(204);
    return response;
}

HttpResponse HttpHandler::redirect(const Router::Result &route) const
{
    HttpResponse response;

    response.setStatusCode(route.statusCode);
    response.setHeader("Location", route.redirUrl);
    response.setHeader("Content-Type", "text/html");
    response.setBody("<!DOCTYPE html><html><body><a href=\""
                     + escapeHtml(route.redirUrl) + "\">"
                     + escapeHtml(route.redirUrl) + "</a></body></html>");
    return response;
}
