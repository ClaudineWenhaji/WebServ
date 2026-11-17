/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpRequest.cpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: clwenhaj <clwenhaj@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:18:05 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 14:18:37 by clwenhaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/HttpRequest.hpp"

HttpRequest::HttpRequest()
{

}

void HttpRequest::setMethod(const std::string &value)
{
    _method = value;
}

void HttpRequest::setUri(const std::string &value)
{
    _uri = value;
}

void HttpRequest::setVersion(const std::string &value)
{
     _version = value;
}

void HttpRequest::setHeader(const std::string &key, const std::string &value)
{
    _headers[key] = value;
}

void HttpRequest::appendBody(const std::string &data, size_t offset, size_t length)
{
    _body.append(data, offset, length);
}

const std::string &HttpRequest::getMethod() const
{
    return _method;
}

const std::string &HttpRequest::getUri() const
{
    return _uri;
}

const std::string &HttpRequest::getVersion() const
{
    return _version;
}

const std::string &HttpRequest::getBody() const
{
    return _body;
}

std::string HttpRequest::getHeader(const std::string &key) const
{
    std::map<std::string, std::string>::const_iterator it = _headers.find(key);
    return it == _headers.end() ? "" : it->second;
}

bool HttpRequest::hasHeader(const std::string &key) const
{
    return _headers.find(key) != _headers.end();
}
