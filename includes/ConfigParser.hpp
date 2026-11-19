/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ConfigParser.hpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 19:14:02 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/16 04:26:42 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <vector>
#include <set>
#include "ServerConfig.hpp"
#include "LocationConfig.hpp"
#include "../includes/Token.hpp"

class ConfigParser {
    private:
        ServerConfig        _serverBlock(void);
        LocationConfig      _locationBlock(void);
        void                _directiveServer(ServerConfig& server,
                                std::set<std::string>& seen);
        void                _directiveLocation(LocationConfig& location,
                                std::set<std::string>& seen);
        void                _setIndex(std::vector<std::string>& index);
        bool                _onOff(void);
        void                _once(std::set<std::string>& seen,
                                const std::string& word, int line) const;
        void                _validate(const std::vector<ServerConfig>& servers,
                                const std::vector<int>& lines) const;
        void                _error(int line, const std::string& msg) const;
        int                 _toInt(int line, const std::string& value) const;
        size_t              _toSize(int line, const std::string& value) const;
        const   Token&      _see(void) const;
        void                _next(void);
        std::string         _require(Token::TokenType type);
        size_t              _currentIndex;
        std::vector<Token>  _tokens;

    public:
        ConfigParser(const std::string& path);
        ~ConfigParser(void);
        ConfigParser(const ConfigParser& other);
        ConfigParser&   operator=(const ConfigParser& other);
        std::vector<ServerConfig> parse(void);
};

#endif
