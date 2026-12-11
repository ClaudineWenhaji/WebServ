// transforme la sortie brute (rawOutput) produite par le processus CGI (stdout) 
// en un objet HttpResponse exploitable par le serveur, 
// tout en validant que la sortie respecte les regles du protocole CGI/1.1 et du serveur. 
// Si le format est invalide, parse() retourne false (ce qui declenchera un 502 Bad Gateway cote CgiManager).

#include "../../includes/CgiParseResponse.hpp"
#include <sstream>
#include <cctype>

std::string CgiParseResponse::trim(const std::string &value)
{
    std::size_t start = value.find_first_not_of(" \t");

    if (start == std::string::npos)
        return "";

    std::size_t end = value.find_last_not_of(" \t");

    return value.substr(start, end - start + 1);
}

std::string CgiParseResponse::lower(const std::string &value)
{
    std::string result = value;

    for (std::size_t i = 0; i < result.size(); ++i)
    {
        result[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[i])));
    }

    return result;
}

// vérifie que le nom contient uniquement des caractères autorisés.
// Lecture et Validation des entetes CGI
// qui ne contiennent que des token HTTP valides
bool CgiParseResponse::validHeaderName(const std::string &name)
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

// Separation des entetes/corps
// transforme la sortie CGI en un objet HttpResponse
bool CgiParseResponse::parse(const std::string &rawOutput, HttpResponse &response)
{
    // rechercher la ligne vide qui sépare les headers du body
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
        return false; // 502

    // avec la position du séparateur, nous pouvons découper rawOutput en deux parties.
    std::string headersBlock = rawOutput.substr(0, separator);
    std::string body = rawOutput.substr(separator + separatorSize);

    std::istringstream stream(headersBlock);    // pour parcourir les headers ligne par ligne
    std::string line;               // la ligne actuellement analysée

    int statusCode = 200;           // Code HTTP, initialisé à 200
    
    // Pour detecter les doublons
    bool hasStatus = false;         //Status a déjà été rencontré
    bool hasContentType = false;    //Content-Type a déjà été rencontré
    bool hasLocation = false;       //Location a déjà été rencontré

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

        // refuse les caractères de contrôle ASCII
        for (std::size_t i = 0; i < value.size(); ++i)
        {
            unsigned char c = static_cast<unsigned char>(value[i]);
            if ((c < 32 && c != '\t') || c == 127)
                return false;
        }

        std::string key = lower(name);

        if (key == "status")        // le header Status (code de statut HTTP)
        {
            if (hasStatus || value.size() < 3) // pas dupliquer
                return false;

            for (std::size_t i = 0; i < 3; ++i)
            {
                if (value[i] < '0' || value[i] > '9') // caracteres sont des chiffres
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
        else if (key == "content-type") // le header Content-Type
        {
            if (hasContentType || value.empty()) // doublon ou vide
                return false;

            response.setHeader("Content-Type", value);
            hasContentType = true;
        }
        else if (key == "location")     // le header Location
        {
            if (hasLocation || value.empty())
                return false;

            response.setHeader("Location", value);
            hasLocation = true;
        }
        else if (key == "content-length"    // On ignore ces headers qui doivent être gérés par le serveur
            || key == "transfer-encoding"
            || key == "connection"
            || key == "keep-alive"
            || key == "upgrade"
            || key == "trailer"
            || key == "te"
            || key == "proxy-connection") // Le CGI est responsable du contenu, mais Webserv reste responsable du protocole HTTP
        {
            continue;
        }
        else
        {
            response.setHeader(key, value); // Tous les autres headers sont transmis à l'objet HttpResponse.
        }
    }

    if (!hasStatus && hasLocation) // Si on a un header Location mais pas de Status alors on adopte le status 302
        statusCode = 302;

    // Si on n'a pas de Content-Type et le body n'est pas vide
    // Si on a ni Content-Type ni Location, la réponse est refusée, sauf pour les codes 204 et 304
    if (!hasContentType && !hasLocation && statusCode != 204 && statusCode != 304)
    {
        if (!body.empty()) 
            return false;
    }

    // Les réponses HTTP 204 et 304 ne doivent pas avoir de body donc on vide le body.
    if (statusCode == 204 || statusCode == 304)
        body.clear();

    response.setStatusCode(statusCode);
    response.setBody(body);
    return true;        // la construction de l'objet réponse a réussi
}