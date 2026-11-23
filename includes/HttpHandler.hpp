/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpHandler.hpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rhorace <rhorace@student.42paris.fr>       +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:19:22 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 13:19:44 by rhorace          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */


#ifndef HTTPHANDLER_HPP
#define HTTPHANDLER_HPP

#include "HttpRequest.hpp"
#include "HttpResponse.hpp"
#include "ServerConfig.hpp"
#include "LocationConfig.hpp"
#include <string>

class HttpHandler
{
    private:
        const ServerConfig &_config;

        const LocationConfig *findLocation(
            const std::string &path) const;

        HttpResponse directoryListing(const std::string &directory,
                                      const std::string &uri) const;

        std::string contentType(
            const std::string &path) const;

		HttpResponse errorResponse(int code) const;

    public:
        HttpHandler(const ServerConfig &config);
        ~HttpHandler();

        HttpResponse handleRequest(
            const HttpRequest &request) const;
};

#endif

