/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpHandler.cpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: clwenhaj <clwenhaj@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:17:29 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 14:17:54 by clwenhaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/HttpHandler.hpp"
#include <fstream>
#include <sstream>

HttpHandler::HttpHandler(const std::string &root) : _root(root)
{
}

HttpHandler::~HttpHandler()
{
}

std::string HttpHandler::contentType(const std::string &path) const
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

HttpResponse HttpHandler::handleRequest(const HttpRequest &request) const
{
    HttpResponse response;

    if (request.getMethod() != "GET")
    {
        response.setStatusCode(405);
        response.setHeader("Allow", "GET");
        return response;
    }

    std::string path = request.getUri();

    size_t query = path.find('?');
    if (query != std::string::npos)
        path.erase(query);

    if (path.empty() || path[0] != '/')
    {
        response.setStatusCode(400);
        return response;
    }

    // Protection contre les chemins non sûrs.
    if (path.find('%') != std::string::npos ||
        path.find('\\') != std::string::npos ||
        path.find("//") != std::string::npos ||
        path == "/.." ||
        path.find("/../") != std::string::npos ||
        path.find("/./") != std::string::npos ||
        (path.size() >= 3 && path.substr(path.size() - 3) == "/.."))
    {
        response.setStatusCode(403);
        return response;
    }

    if (path == "/")
        path = "/index.html";

    std::string filename = _root + path;

    std::ifstream file(filename.c_str(), std::ios::binary);

    if (!file)
    {
        response.setStatusCode(404);
        return response;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();

    if (file.bad())
    {
        response.setStatusCode(500);
        return response;
    }

    response.setStatusCode(200);
    response.setBody(buffer.str());
    response.setHeader("Content-Type", contentType(filename));

    return response;
}
