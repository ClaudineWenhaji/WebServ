/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpHandler.hpp                                    :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rhorace <rhorace@learner.42.tech>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:19:22 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/16 14:03:42 by rhorace          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef HTTPHANDLER_HPP
#define HTTPHANDLER_HPP

#include "HttpRequest.hpp"
#include "HttpResponse.hpp"
#include <string>

class HttpHandler
{
    private:
        std::string _root;

        std::string contentType(const std::string &path) const;
		HttpResponse errorResponse(int code) const;
		/*Nous pourrons alors remplacer :
			response.setStatusCode(404);
			return response;
		Par :
			return errorResponse(404);
		*/

    public:
        HttpHandler(const std::string &root);
        ~HttpHandler();

        HttpResponse handleRequest(const HttpRequest &request) const;
};

#endif
