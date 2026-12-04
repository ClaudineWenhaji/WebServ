/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Router.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/26 00:11:21 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/29 00:36:37 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef ROUTER_HPP
#define ROUTER_HPP

#include <string>
#include <utility>
#include <vector>
#include <cstddef>
#include <deque>
#include "ServerConfig.hpp"
#include "LocationConfig.hpp"

// Déterminer le type de traitement
class   Router {
    public:
        enum    Action {
            STATICFILE,
            AUTOINDEX,
            CGI,
            UPLOAD,
            ACT_DELETE,
            REDIRECTION,
            ACT_ERROR
        };

        struct  MiniRequest {
            std::string                 method;
            std::string                 uri;
            std::string                 host;
            size_t                      contentLength;
            bool                        contentLengthSet;
            std::pair<std::string, int> listenSocket;

            MiniRequest(): contentLength(0), contentLengthSet(false) {}
        };

        struct Result
        {
                Action                              action;
                int                                 statusCode;
                const ServerConfig                  *server;
                const LocationConfig                *location;
                std::vector<LocationConfig::Method> allowMethods;
                std::string                         filePath;
                std::string                         queryString;
                std::string                         cgiInterpreter;
                std::string                         scriptName;
                std::string                         pathInfo;
                std::string                         redirUrl;
                std::string                         uploadDir;
                size_t                              maxBodySize;
                int                                 serverPort;

                Result(): action(ACT_ERROR), statusCode(0), server(NULL),
                        location(NULL), maxBodySize(0), serverPort(0) {}

                Result(Action a, int code, const ServerConfig* serv):
                        action(a), statusCode(code), server(serv),
                        location(NULL), maxBodySize(0), serverPort(0) {}
        };

        Router(std::vector<ServerConfig> const& servers);
        ~Router(void);
        Router(const Router& other);
        Router& operator=(const Router& other);
        Result          route(MiniRequest const& request) const;
        std::string     errorPagePath(ServerConfig  const& server,
                int code) const;

    private:
        std::vector<ServerConfig>   _servers;
        std::vector<LocationConfig> _defaultLocations;

        int                     _serverChoice(MiniRequest const& request) const;
        bool                    _cleanURI(Result& result,
                MiniRequest const &request, std::string& cleanPath) const;
        const LocationConfig*   _locationChoice(int indexServer,
                std::string const& path_) const;
        bool                    _verifyRules(MiniRequest const & request,
                Result &result) const;
        std::string             _buildPath(const LocationConfig* location,
                std::string const& path_) const;
        void                    _selectAction(std::string const& method,
                std::string const& cleanPath, Result& result) const;
        static std::string      _decodeXX(const std::string& uri);
        static std::string      _stripPort(const std::string& host);
        static bool             _matchPrefix(const std::string& path_,
                const std::string& prefix);
        static  std::string     _extensionFile(const std::string& filePath);
        static bool             _manageQueue(const std::string&sub,
                std::deque<std::string>& que);
        static void             _handleFile(const std::string& method,
                Result& result);
        Router(void);
        bool _resolveCgiPath(const std::string &cleanPath, Result &result) const;
};

#endif
