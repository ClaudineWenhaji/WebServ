/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpRequest.hpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rhorace <rhorace@student.42paris.fr>       +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:20:02 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 15:42:15 by rhorace          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef HTTPREQUEST_HPP
#define HTTPREQUEST_HPP

#include <cstddef>
#include <map>
#include <string>

class HttpRequest
{
    private:
        std::string                         _method;
        std::string                         _uri;
        std::string                         _version;
        std::map<std::string, std::string>  _headers;
        std::string                         _body;

    public:
        HttpRequest();
        void setMethod(const std::string &value);
        void setUri(const std::string &value);
        void setVersion(const std::string &value);
        void setHeader(const std::string &key, const std::string &value);
        void appendBody(const std::string &data, size_t offset, size_t length);
        const std::string &getMethod() const;
        const std::string &getUri() const;
        const std::string &getVersion() const;
        const std::string &getBody() const;
        std::string getHeader(const std::string &key) const;
        const std::map<std::string, std::string> &getHeaders() const;
        bool hasHeader(const std::string &key) const;
};

#endif
