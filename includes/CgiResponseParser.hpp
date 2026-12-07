#ifndef CGIRESPONSEPARSER_HPP
# define CGIRESPONSEPARSER_HPP

#include <string>
#include "HttpResponse.hpp"

class CgiResponseParser 
{
    public:
        static bool parse(const std::string &rawOutput, HttpResponse &response);

    private:
        static std::string trim(const std::string &value);
		static std::string lower(const std::string &value);
        static bool validHeaderName(const std::string &name);
};

#endif