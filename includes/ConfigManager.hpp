#ifndef CONFIGMANAGER_HPP
# define CONFIGMANAGER_HPP

#include "webserv.hpp"

class ConfigParser
{
    private:
        std::string     _filepath;
        Config          _config;
        bool            _in_server;
        bool            _in_location;
        ServerConfig    _current_server;
        LocationConfig  _current_location;

        std::string trim(const std::string& str);
        void        throwConfigError(const std::string& message) const;
        void        removeSemiColon(std::string& str);
        void        parseLocationDirective(const std::string& line, LocationConfig& current_location);
        void        parseServerDirective(const std::string& line, ServerConfig& current_server);


    public:
        ConfigParser(const std::string& filepath);
        ~ConfigParser();

        Config      parse();
};

#endif