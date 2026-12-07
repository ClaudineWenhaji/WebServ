#ifndef CGIENVIRONMENT_HPP
# define CGIENVIRONMENT_HPP

#include "Router.hpp"
#include "HttpRequest.hpp"
#include <string>
#include <vector>

class CgiEnvironment 
{
    public:
        static std::string getAbsolutePath(const std::string &path);
        static std::vector<std::string> buildEnvironment(
                                                        const HttpRequest &request, 
                                                        const Router::Result &route, 
                                                        const std::string &scriptPath);
        static std::vector<char *> toCharArray(const std::vector<std::string> &values); // On a besoin d'un char*** pour execve()

    private:
        static std::string lower(const std::string &value);
        static std::string toCgiHeaderName(const std::string &name);
};

#endif