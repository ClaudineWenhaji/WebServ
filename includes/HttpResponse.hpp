/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpResponse.hpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rhorace <rhorace@student.42paris.fr>       +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:20:13 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 15:43:12 by rhorace          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef HTTPRESPONSE_HPP
#define HTTPRESPONSE_HPP

#include <string>
#include <map>

// Construire la réponse HTTP
class HttpResponse
{
    private:
        int                                 _statusCode;
        std::string                         _body;
        std::map<std::string, std::string>  _headers;

        std::string reasonPhrase() const;

    public:
        HttpResponse();
        ~HttpResponse();

        void setStatusCode(int code);
        void setBody(const std::string &body);
        void setHeader(const std::string &key, const std::string &value);

        std::string serialize() const;
};

#endif
