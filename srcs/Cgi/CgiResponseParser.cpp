#include "../../includes/CgiResponseParser.hpp"
#include <sstream>
#include <cctype>

std::string CgiResponseParser::trim(const std::string &value)
{
    std::size_t start = value.find_first_not_of(" \t");

    if (start == std::string::npos)
        return "";

    std::size_t end = value.find_last_not_of(" \t");

    return value.substr(start, end - start + 1);
}

std::string CgiResponseParser::lower(const std::string &value)
{
    std::string result = value;

    for (std::size_t i = 0; i < result.size(); ++i)
    {
        result[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[i])));
    }

    return result;
}

bool CgiResponseParser::validHeaderName(const std::string &name)
{
    if (name.empty())
        return false;

    for (std::size_t i = 0; i < name.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(name[i]);

        if ((c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9'))
            continue;

        if (std::string("!#$%&'*+-.^_`|~").find(c) != std::string::npos)
            continue;

        return false;
    }

    return true;
}

bool CgiResponseParser::parse(const std::string &rawOutput, HttpResponse &response)
{
    std::size_t separator = rawOutput.find("\r\n\r\n");
    std::size_t separatorSize = 4;
    std::size_t lfSeparator = rawOutput.find("\n\n");

    if (lfSeparator != std::string::npos 
        && (separator == std::string::npos || lfSeparator < separator))
    {
        separator = lfSeparator;
        separatorSize = 2;
    }

    if (separator == std::string::npos)
        return false;

    std::string headersBlock = rawOutput.substr(0, separator);
    std::string body = rawOutput.substr(separator + separatorSize);

    std::istringstream stream(headersBlock);
    std::string line;

    int statusCode = 200;
    bool hasStatus = false;
    bool hasContentType = false;
    bool hasLocation = false;

    while (std::getline(stream, line))
    {
        if (!line.empty() && line[line.size() - 1] == '\r')
            line.erase(line.size() - 1);

        std::size_t colon = line.find(':');
        if (colon == std::string::npos)
            return false;

        std::string name = line.substr(0, colon);
        std::string value = trim(line.substr(colon + 1));

        if (!validHeaderName(name))
            return false;

        for (std::size_t i = 0; i < value.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(value[i]);
            if ((c < 32 && c != '\t') || c == 127)
                return false;
        }

        std::string key = lower(name);

        if (key == "status")
        {
            if (hasStatus || value.size() < 3)
                return false;

            for (std::size_t i = 0; i < 3; ++i)
            {
                if (value[i] < '0' || value[i] > '9')
                    return false;
            }

            if (value.size() > 3 && value[3] != ' ')
                return false;

            statusCode = (value[0] - '0') * 100
                       + (value[1] - '0') * 10
                       + (value[2] - '0');

            if (statusCode < 200 || statusCode > 599)
                return false;

            hasStatus = true;
        }
        else if (key == "content-type")
        {
            if (hasContentType || value.empty())
                return false;

            response.setHeader("Content-Type", value);
            hasContentType = true;
        }
        else if (key == "location")
        {
            if (hasLocation || value.empty())
                return false;

            response.setHeader("Location", value);
            hasLocation = true;
        }
        else if (key == "content-length"
            || key == "transfer-encoding"
            || key == "connection"
            || key == "keep-alive"
            || key == "upgrade"
            || key == "trailer"
            || key == "te"
            || key == "proxy-connection")
        {
            continue;
        }
        else
        {
            response.setHeader(key, value);
        }
    }

    if (!hasStatus && hasLocation)
        statusCode = 302;

    if (!hasContentType && !hasLocation && statusCode != 204 && statusCode != 304)
    {
        if (!body.empty())
            return false;
    }

    response.setStatusCode(statusCode);
    response.setBody(body);
    return true;
}