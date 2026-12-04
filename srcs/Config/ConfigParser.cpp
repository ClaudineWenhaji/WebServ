/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   ConfigParser.cpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: vnaoussi <vnaoussi@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 20:10:31 by vnaoussi          #+#    #+#             */
/*   Updated: 2026/11/26 03:52:50 by vnaoussi         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include <stdexcept>
#include <sstream>
#include <set>
#include <algorithm>
#include "../../includes/utils.hpp"
#include "../../includes/LocationConfig.hpp"
#include "../../includes/ConfigParser.hpp"

ConfigParser::ConfigParser(const std::string& path) {
     _tokens = Token::tokenize(path);
     _currentIndex = 0;
}

ConfigParser::~ConfigParser(void) {}

ConfigParser::ConfigParser(const ConfigParser& other) {
    _tokens = other._tokens;
    _currentIndex = other._currentIndex;
}

ConfigParser&   ConfigParser::operator=(const ConfigParser& other) {
    if (this != &other) {
        _tokens = other._tokens;
        _currentIndex = other._currentIndex;
    }

    return (*this);
}

const Token&    ConfigParser::_see(void) const {
    return (_tokens[_currentIndex]);
}

void    ConfigParser::_next(void) {
    if (_tokens[_currentIndex].type != Token::TOKEN_EOF)
        _currentIndex++;
}

std::string ConfigParser::_require(Token::TokenType type) {
    Token   token = _tokens[_currentIndex];
    if (token.type != type) {
        std::stringstream ss;

        ss << "config error: line " << token.line << ": ";
        if (token.type == Token::TOKEN_EOF)
            ss << "unexpected end of file";
        else if (type == Token::WORD)
            ss << "expected a word, found '" << token.value << "'";
        else
            ss << "expected '" << Token::convertTokenTypeToStr(type)
                << "', found '" << token.value << "'";

        throw std::runtime_error(ss.str());
    }
    _next();
    return (token.value);
}

void ConfigParser::_setIndex(std::vector<std::string>& index) {
    std::string value = _require(Token::WORD);
    index.push_back(value);
    Token   token = _see();
    while (token.type == Token::WORD)
    {
        index.push_back(token.value);
        _next();
        token = _see();
    }
}

void    ConfigParser::_error(int line, const std::string& msg) const {
    std::stringstream   ss;

    ss << "config error: line " << line << ": " << msg;
    throw std::runtime_error(ss.str());
}

int     ConfigParser::_toInt(int line, const std::string& value) const {
    try {
        return (strToInt(value));
    } catch (const std::exception& e) {
        _error(line, e.what());
    }
    return (0);
}

size_t  ConfigParser::_toSize(int line, const std::string& value) const {
    try {
        return (strToSize(value));
    } catch (const std::exception& e) {
        _error(line, e.what());
    }
    return (0);
}

void    ConfigParser::_once(std::set<std::string>& seen,
        const std::string& word, int line) const {
    if (!seen.insert(word).second)
        _error(line, "directive '" + word + "' is duplicated");
}

bool    ConfigParser::_onOff(void) {
    int         line = _see().line;
    std::string statut = _require(Token::WORD);

    if (statut != "on" && statut != "off")
        _error(line, "autoindex expects 'on' or 'off', found '" + statut + "'");
    return (statut == "on");
}

void    ConfigParser::_directiveLocation(LocationConfig& location,
        std::set<std::string>& seen) {
    int         line = _see().line;
    std::string word = _require(Token::WORD);

    if (word == "limit_except")
        word = "allowed_methods";
    if (word != "cgi_extension")
        _once(seen, word, line);

    if (word == "root") {
        location.root = _require(Token::WORD);
        location.rootSet = true;
        _require(Token::SEMICOLON);
    } else if (word == "index") {
        _setIndex(location.index);
        location.indexSet = true;
        _require(Token::SEMICOLON);
    } else if (word == "autoindex") {
        location.autoIndex = _onOff();
        location.autoIndexSet = true;
        _require(Token::SEMICOLON);
    } else if (word == "client_max_body_size") {
        std::string value = _require(Token::WORD);
        location.maxBodySize = _toSize(line, value);
        location.maxBodySizeSet = true;
        _require(Token::SEMICOLON);
    } else if (word == "return") {
        std::string code = _require(Token::WORD);
        std::string path = _require(Token::WORD);
        int status = _toInt(line, code);
        if (status < 300 || status > 399)
            _error(line, "return: code must be between 300 and 399");
        location.redirect = std::make_pair(status, path);
        _require(Token::SEMICOLON);
    } else if (word == "upload") {
        location.uploadDir = _require(Token::WORD);
        _require(Token::SEMICOLON);
    } else if (word == "cgi_extension") {
        std::string extension = _require(Token::WORD);
        std::string path = _require(Token::WORD);
        if (extension.empty() || extension[0] != '.')
            _error(line, "cgi_extension: extension must start with '.'");
        if (location.cgis.count(extension))
            _error(line, "cgi_extension: '" + extension + "' is duplicated");
        location.cgis[extension] = path;
        _require(Token::SEMICOLON);
    } else if (word == "allowed_methods") {
        std::string value = _require(Token::WORD);
        while (true) {
            LocationConfig::Method  method
                = LocationConfig::convertStrToMethod(value);
            if (method == LocationConfig::NONE)
                _error(line, "unknown method '" + value + "'");
            if (std::find(location.allowMethods.begin(),
                        location.allowMethods.end(), method)
                    == location.allowMethods.end())
                location.allowMethods.push_back(method);
            if (_see().type != Token::WORD)
                break ;
            value = _require(Token::WORD);
        }
        _require(Token::SEMICOLON);
    } else {
        _error(line, "unknown directive '" + word + "' in location block");
    }
}

LocationConfig  ConfigParser::_locationBlock(void) {
    LocationConfig          location;
    std::set<std::string>   seen;
    int                     line = _see().line;

    location.path = _require(Token::WORD);
    if (location.path[0] != '/')
        _error(line, "location path must start with '/', found '"
                + location.path + "'");
    _require(Token::OPEN_BRACE);
    Token token = _see();
    while (token.type != Token::TOKEN_EOF && token.type != Token::CLOSE_BRACE) {
        _directiveLocation(location, seen);
        token = _see();
    }
    _require(Token::CLOSE_BRACE);
    if (location.allowMethods.empty())
        location.allowMethods.push_back(LocationConfig::GET);

    return (location);
}

void    ConfigParser::_directiveServer(ServerConfig& server,
        std::set<std::string>& seen) {
    int         line = _see().line;
    std::string word = _require(Token::WORD);

    if (word != "listen" && word != "error_page" && word != "location")
        _once(seen, word, line);
    if (word == "root") {
        server.root = _require(Token::WORD);
        _require(Token::SEMICOLON);
    } else if (word == "index") {
        _setIndex(server.index);
        _require(Token::SEMICOLON);
    } else if (word == "autoindex") {
        server.autoIndex = _onOff();
        _require(Token::SEMICOLON);
    } else if (word == "listen") {
        std::string value = _require(Token::WORD);
        std::string::size_type  p = value.find(':');
        std::string             interface = "0.0.0.0";
        int                     port;

        if (p != std::string::npos) {
            interface = value.substr(0, p);
            port = _toInt(line, value.substr(p + 1));
        } else {
            port = _toInt(line, value);
        }
        if (interface.empty())
            _error(line, "listen: missing host before ':'");
        if (port < 1 || port > 65535)
            _error(line, "listen: port must be between 1 and 65535");
        std::pair<std::string, int> listen = std::make_pair(interface, port);
        if (std::find(server.listens.begin(), server.listens.end(), listen)
                != server.listens.end())
            _error(line, "listen: '" + value + "' is duplicated");
        server.listens.push_back(listen);
        _require(Token::SEMICOLON);
    } else if (word == "server_name") {
        std::string name = _require(Token::WORD);
        server.serverNames.push_back(toLower(name));
        Token   token = _see();
        while (token.type == Token::WORD) {
            server.serverNames.push_back(toLower(token.value));
            _next();
            token = _see();
        }
        _require(Token::SEMICOLON);
    } else if (word == "client_max_body_size") {
        std::string value = _require(Token::WORD);
        server.maxBodySize = _toSize(line, value);
        _require(Token::SEMICOLON);
    } else if (word == "error_page") {
        std::string error = _require(Token::WORD);
        std::string value = _require(Token::WORD);
        int code = _toInt(line, error);
        if (code < 300 || code > 599)
            _error(line, "error_page: code must be between 300 and 599");
        if (server.errorPages.count(code))
            _error(line, "error_page: code " + error + " is duplicated");
        server.errorPages[code] = value;
        _require(Token::SEMICOLON);
    } else if (word == "location") {
        LocationConfig location = _locationBlock();
        for (std::vector<LocationConfig>::const_iterator it
                = server.locations.begin(); it != server.locations.end(); ++it)
            if (it->path == location.path)
                _error(line, "location '" + location.path + "' is duplicated");
        server.locations.push_back(location);
    } else {
        _error(line, "unknown directive '" + word + "' in server block");
    }
}

ServerConfig    ConfigParser::_serverBlock(void) {
    int         line = _see().line;
    std::string word = _require(Token::WORD);

    if (word != "server")
        _error(line, "expected 'server', found '" + word + "'");
    _require(Token::OPEN_BRACE);

    ServerConfig            server;
    std::set<std::string>   seen;
    Token                   token = _see();

    while (token.type != Token::TOKEN_EOF && token.type != Token::CLOSE_BRACE) {
        _directiveServer(server, seen);
        token = _see();
    }
    _require(Token::CLOSE_BRACE);
    if (server.listens.empty())
        _error(line, "server block has no 'listen' directive");
    return (server);
}

static bool shareName(const ServerConfig& a, const ServerConfig& b) {
    if (a.serverNames.empty() && b.serverNames.empty())
        return (true);
    for (std::vector<std::string>::const_iterator it = a.serverNames.begin();
            it != a.serverNames.end(); ++it)
        if (std::find(b.serverNames.begin(), b.serverNames.end(), *it)
                != b.serverNames.end())
            return (true);
    return (false);
}

void    ConfigParser::_validate(const std::vector<ServerConfig>& servers,
        const std::vector<int>& lines) const {
    if (servers.empty())
        _error(_see().line, "no server block found");

    for (size_t i = 0; i < servers.size(); i++) {
        for (size_t j = 0; j < i; j++) {
            if (!shareName(servers[i], servers[j]))
                continue ;
            for (size_t k = 0; k < servers[i].listens.size(); k++) {
                if (std::find(servers[j].listens.begin(),
                            servers[j].listens.end(), servers[i].listens[k])
                        != servers[j].listens.end()) {
                    std::stringstream   ss;
                    ss << "server conflicts with server at line " << lines[j]
                        << " (same listen and server_name)";
                    _error(lines[i], ss.str());
                }
            }
        }
    }
}

std::vector<ServerConfig>   ConfigParser::parse(void) {
    std::vector<ServerConfig>   servers;
    std::vector<int>            lines;

    Token   token = _see();
    while (token.type != Token::TOKEN_EOF) {
        lines.push_back(token.line);
        ServerConfig    server = _serverBlock();
        for (std::vector<LocationConfig>::iterator it
                = server.locations.begin(); it != server.locations.end(); it++){
            if (!it->rootSet)
                it->root = server.root;
            if (!it->indexSet)
                it->index = server.index;
            if (!it->autoIndexSet)
                it->autoIndex = server.autoIndex;
            if (!it->maxBodySizeSet)
                it->maxBodySize = server.maxBodySize;
        }
        servers.push_back(server);
        token = _see();
    }
    _validate(servers, lines);
    return (servers);
}
