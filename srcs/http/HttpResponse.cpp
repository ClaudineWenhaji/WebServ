/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpResponse.cpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rhorace <rhorace@student.42paris.fr>       +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:18:19 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 12:55:15 by rhorace          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "HttpResponse.hpp"
#include <sstream>

HttpResponse::HttpResponse() : _statusCode(200)
{
}

HttpResponse::~HttpResponse()
{
}

void HttpResponse::setStatusCode(int code)
{
    _statusCode = code;
}

void HttpResponse::setBody(const std::string &body)
{
    _body = body;
}

void HttpResponse::setHeader(const std::string &key, const std::string &value)
{
    _headers[key] = value;
}

std::string HttpResponse::reasonPhrase() const
{
    switch (_statusCode)
    {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 303: return "See Other";
        case 304: return "Not Modified";
        case 307: return "Temporary Redirect";
        case 308: return "Permanent Redirect";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 409: return "Conflict";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        case 504: return "Gateway Timeout";
        case 505: return "HTTP Version Not Supported";
        default:  return "Unknown";
    }
}

std::string HttpResponse::serialize() const
{
    std::ostringstream response;

    response << "HTTP/1.1 " << _statusCode << " " << reasonPhrase() << "\r\n";

    for (std::map<std::string, std::string>::const_iterator it = _headers.begin(); it != _headers.end(); ++it)
    {
        if (it->first != "Content-Length")
            response << it->first << ": " << it->second << "\r\n";
    }

    if (_statusCode != 204 && _statusCode != 304)
    {
        response << "Content-Length: " << _body.size() << "\r\n";
    }

    response << "\r\n";

    if (_statusCode != 204)
        response << _body;

    return response.str();
}
