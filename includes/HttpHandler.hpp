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
#include "Router.hpp"
#include <string>

// Le Router décide (quel fichier, quelle action, quel code).
// Le HttpHandler exécute cette décision et construit la réponse.
class HttpHandler
{
    private:
        const Router &_router;

        HttpResponse serveFile(const Router::Result &route) const;
        HttpResponse directoryListing(const Router::Result &route,
                                      const std::string &uri) const;
        HttpResponse uploadFile(const HttpRequest &request,
                                const Router::Result &route) const;
        HttpResponse deleteFile(const Router::Result &route) const;
        HttpResponse redirect(const Router::Result &route) const;

        std::string contentType(const std::string &path) const;

    public:
        HttpHandler(const Router &router);
        ~HttpHandler();

        HttpResponse handle(const HttpRequest &request,
                            const Router::Result &route) const;
        HttpResponse errorResponse(const ServerConfig *server, int code,
                                   const Router::Result *route = NULL) const;
};

#endif
