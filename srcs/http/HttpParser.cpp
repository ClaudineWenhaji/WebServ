/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpParser.cpp                                     :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: clwenhaj <clwenhaj@student.42.fr>          +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:17:50 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 14:18:21 by clwenhaj         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../../includes/HttpParser.hpp"
#include <cctype>
#include <limits>

static const size_t MAX_HTTP_LINE = 8192;
static const size_t DEFAULT_BODY_LIMIT = 1048576; // 1 Mio (mébioctet)

// Convertit une chaîne en minuscules, pour comparer les noms des headers sans tenir compte de la casse.
static std::string lower(const std::string &s)
{
    std::string result = s;

    for (size_t i = 0; i < result.size(); ++i)
        result[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[i])));

    return result;
}

// Supprime les espaces et tabulations au début et à la fin d'une chaîne.
static std::string trim(const std::string &s)
{
    size_t first = s.find_first_not_of(" \t");

    if (first == std::string::npos)
        return "";

    size_t last = s.find_last_not_of(" \t");

    return s.substr(first, last - first + 1);
}

// Vérifie si un caractère est autorisé dans un token HTTP.
static bool tokenChar(unsigned char c)
{
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
        return true;

    return std::string("!#$%&'*+-.^_`|~").find(static_cast<char>(c)) != std::string::npos;
}

// Vérifie qu'une chaîne entière constitue un token HTTP valide.
static bool validToken(const std::string &s)
{
    if (s.empty())
        return false;

    for (size_t i = 0; i < s.size(); ++i)
        if (!tokenChar(static_cast<unsigned char>(s[i])))
            return false;

    return true;
}

// Vérifie qu'une valeur de header ne contient pas de caractères de contrôle interdits.
static bool validFieldValue(const std::string &s)
{
    for (size_t i = 0; i < s.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(s[i]);

        if ((c < 32 && c != '\t') || c == 127)
            return false;
    }
    return true;
}

// Convertit un caractère hexadécimal (0–9, A–F, a–f) en valeur numérique.
static int hexValue(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;

    return -1;
}

HttpParser::HttpParser()
    : _state(STATE_REQUEST_LINE),
      _bodyReceived(0), _contentLength(0), _chunkRemaining(0),
      _maxBodySize(DEFAULT_BODY_LIMIT), _chunkCrLfPosition(0),
      _hasContentLength(false), _chunked(false), _errorCode(0) {}

// Enregistre un code d'erreur HTTP et place le parser dans l'état STATE_ERROR.
void HttpParser::fail(int status)
{
    _errorCode = status;
    _state = STATE_ERROR;
}

// Réinitialise les informations de la requête et les compteurs internes, tout en conservant la configuration du parser.
void HttpParser::clearRequest()
{
    _request = HttpRequest();
    _state = STATE_REQUEST_LINE;
    _line.clear();
    _bodyReceived = 0;
    _contentLength = 0;
    _chunkRemaining = 0;
    _chunkCrLfPosition = 0;
    _hasContentLength = false;
    _chunked = false;
    _errorCode = 0;
}

// Réinitialise le parser pour repartir sur une nouvelle analyse.
void HttpParser::reset()
{
    clearRequest();
}

// Prépare l'analyse d'une nouvelle requête uniquement si la précédente est terminée.
void HttpParser::nextRequest()
{
    if (_state == STATE_COMPLETE)
        clearRequest();
}

// Définit la taille maximale autorisée pour le body et vérifie les limites déjà connues.
void HttpParser::setMaxBodySize(size_t size)
{
    _maxBodySize = size;

    size_t received;

    if (_bodyReceived > size)
        received = size;
    else
        received = _bodyReceived;

    if (_state != STATE_ERROR && (_bodyReceived > size || _contentLength > size || _chunkRemaining > size - received))
        fail(413);
}

// Retourne une référence constante vers la requête HTTP analysée.
const HttpRequest &HttpParser::getRequest() const
{
    return _request;
}


// Retourne l'état actuel de la machine à états.
HttpParser::State HttpParser::getState() const
{
    return _state;
}

// Retourne le code d'erreur HTTP enregistré, ou 0 en l'absence d'erreur.
int HttpParser::getErrorCode() const
{
    return _errorCode;
}

// Lit une ligne terminée par \r\n, en contrôlant sa syntaxe et sa longueur.
bool HttpParser::readLine(const std::string &data, size_t &position, int limitStatus, bool &complete)
{
    complete = false;

    while (position < data.size())
    {
        if (_line.size() >= MAX_HTTP_LINE)
        {
            fail(limitStatus);
            return false;
        }

        char c = data[position++];

        // Détecter la fin d'une ligne
        if (c == '\n')
        {
            if (_line.empty() || _line[_line.size() - 1] != '\r')
            {
                fail(400);
                return false;
            }

            _line.erase(_line.size() - 1); // Supprime le dernier caractère (\r)
            complete = true;
            return true;
        }

        // Convertir le caractère en unsigned char
        unsigned char uc = static_cast<unsigned char>(c);

        if ((uc < 32 && uc != '\r' && uc != '\t') || uc == 127)
        {
            fail(400);
            return false;
        }

        _line.push_back(c); // Ajouter le caractère à _line
    }
    return true;
}

// Extrait et valide la méthode HTTP, l'URI et la version du protocole.
bool HttpParser::parseRequestLine(const std::string &line)
{
    size_t a = line.find(' ');

    if (a == std::string::npos || a == 0)
        return false;

    size_t b = line.find(' ', a + 1);

    if (b == std::string::npos || b == a + 1 || line.find(' ', b + 1) != std::string::npos)
        return false;

    std::string method = line.substr(0, a);
    std::string uri = line.substr(a + 1, b - a - 1);
    std::string version = line.substr(b + 1);

    if (!validToken(method) || uri.empty() || uri[0] != '/')
        return false;

    for (size_t i = 0; i < uri.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(uri[i]);

        if (c <= 32 || c == 127)
            return false;
    }

    if (version.size() != 8 || version.substr(0, 5) != "HTTP/" ||
        version[5] < '0' || version[5] > '9' || version[6] != '.' ||
        version[7] < '0' || version[7] > '9')
        return false;

    if (version != "HTTP/1.1" && version != "HTTP/1.0")
    {
        fail(505);
        return false;
    }

    _request.setMethod(method);
    _request.setUri(uri);
    _request.setVersion(version);

    return true;
}

// Convertit la taille annoncée du body en nombre, en vérifiant sa validité et la limite configurée.
bool HttpParser::parseContentLength(const std::string &s)
{
    if (s.empty())
        return false;

    size_t n = 0;

    for (size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] < '0' || s[i] > '9')
            return false;

        size_t digit = static_cast<size_t>(s[i] - '0');

        if (n > (std::numeric_limits<size_t>::max() - digit) / 10)
            return false;

        n = n * 10 + digit;
    }

    if (n > _maxBodySize)
    {
        fail(413);
        return false;
    }

    _contentLength = n;
    _hasContentLength = true;

    return true;
}

// Analyse un header et traite les champs particuliers comme Content-Length et Transfer-Encoding.
bool HttpParser::parseHeader(const std::string &line)
{
    size_t colon = line.find(':');

    if (colon == std::string::npos)
        return false;

    std::string key = lower(line.substr(0, colon));
    std::string value = trim(line.substr(colon + 1));

    if (!validToken(key) || !validFieldValue(value))
        return false;

    if (key == "content-length")
    {
        if (_request.hasHeader(key) || _chunked || !parseContentLength(value))
            return false;
    }
    else if (key == "transfer-encoding")
    {
        if (_request.hasHeader(key) || _hasContentLength)
            return false;

        if (lower(value) != "chunked")
        {
            fail(501);
            return false;
        }

        _chunked = true;
    }
    else if (key == "host")
    {
        if (_request.hasHeader(key) || value.empty() || value.find(',') != std::string::npos)
            return false;
    }
    else if (_request.hasHeader(key))
    {
        std::string separator;

        if (key == "cookie")
            separator = "; ";
        else
            separator = ", ";
        value = _request.getHeader(key) + separator + value;
    }
    _request.setHeader(key, value);

    return true;
}

// Vérifie les conditions de fin des headers et détermine si le parser doit lire un body classique, un body chunked ou terminer la requête.
bool HttpParser::finishHeaders()
{
    if (_request.getVersion() == "HTTP/1.1" && !_request.hasHeader("host"))
        return false;

    if (_chunked)
        _state = STATE_CHUNK_SIZE;
    else if (_contentLength != 0)
        _state = STATE_BODY;
    else _state = STATE_COMPLETE;

    return true;
}

// Lit la taille hexadécimale d'un chunk et vérifie que le body ne dépasse pas la limite autorisée.
bool HttpParser::parseChunkSize(const std::string &line)
{
    size_t end = line.find(';');

    if (end == std::string::npos)
        end = line.size();

    if (end == 0)
        return false;

    size_t n = 0;

    for (size_t i = 0; i < end; ++i)
    {
        int digit = hexValue(line[i]);

        if (digit < 0)
            return false;

        if (n > (std::numeric_limits<size_t>::max() - static_cast<size_t>(digit)) / 16)
        {
            fail(413);
            return false;
        }

        n = n * 16 + static_cast<size_t>(digit);
    }

    if (n > _maxBodySize - _bodyReceived)
    {
        fail(413);
        return false;
    }

    _chunkRemaining = n;

    if (n == 0)
        _state = STATE_TRAILERS;
    else
        _state = STATE_CHUNK_DATA;

    return true;
}

// Vérifie les headers supplémentaires placés après le dernier chunk, sans les conserver dans notre implémentation.
bool HttpParser::parseTrailer(const std::string &line)
{
    size_t colon = line.find(':');

    if (colon == std::string::npos)
        return false;

    std::string key = lower(line.substr(0, colon));
    std::string value = trim(line.substr(colon + 1));

    if (!validToken(key) || !validFieldValue(value))
        return false;

    if (key == "content-length" || key == "transfer-encoding" ||
        key == "host" || key == "connection" || key == "trailer" ||
        key == "authorization" || key == "cookie")
        return false;

    return true;
}

/* Permet de recevoir progressivement une requête HTTP, de l'analyser et de
déterminer si elle est complète, incomplète ou invalide.
Elle conserve son état entre les appels, afin de reprendre l'analyse exactement
là où elle s'était arrêtée. */

HttpParser::ParseResult HttpParser::feed(const std::string &data, size_t &consumed)
{
    consumed = 0;

    if (_state == STATE_ERROR)
        return PARSE_ERROR;

    if (_state == STATE_COMPLETE)
        return PARSE_COMPLETE;

    // Traite les octets disponibles, tant qu'il en reste.
    while (consumed < data.size())
    {
        // 1. REQUEST LINE : Lire la méthode, l'URI et la version HTTP
        if (_state == STATE_REQUEST_LINE)
        {
            bool complete = false;

            // Les caractères incomplets sont conservés dans _line par readline() entre les appels à feed().
            if (!readLine(data, consumed, 414, complete)) // 414	URI Too Long
                return PARSE_ERROR;

            if (!complete)
                return PARSE_INCOMPLETE;

            /*Echanger le contenu des deux chaînes, sans recopier les caractères.
            Après l'échange :
                - line contient la ligne complète.
                - _line devient vide, puisqu'au départ line était vide.
            Le parseur est prêt à accumuler la ligne suivante.*/
            std::string line;
            line.swap(_line);

            if (!parseRequestLine(line))
            {
                if (_state != STATE_ERROR)
                    fail(400); // Bad Request
                return PARSE_ERROR;
            }

            _state = STATE_HEADERS;
            continue;
        }

        // 2. HEADERS : Lire les en-têtes HTTP
        if (_state == STATE_HEADERS)
        {
            bool complete = false;

            if (!readLine(data, consumed, 431, complete)) // 431	Request Header Fields Too Large
                return PARSE_ERROR;

            if (!complete)
                return PARSE_INCOMPLETE;

            std::string line;
            line.swap(_line);

            // Ligne vide : fin des headers
            if (line.empty())
            {
                if (!finishHeaders()) // _contentLength ? _chunked ?
                {
                    if (_state != STATE_ERROR)
                        fail(400);
                    return PARSE_ERROR;
                }

                if (_state == STATE_COMPLETE)
                    return PARSE_COMPLETE;
            }
            else
            {
                if (!parseHeader(line))
                {
                    if (_state != STATE_ERROR)
                        fail(400);
                    return PARSE_ERROR;
                }
            }

            continue;
        }

        // 3. BODY : Lire le corps avec Content-Length
        if (_state == STATE_BODY)
        {
            // nombre d'octets restant à recevoir
            size_t remaining = _contentLength - _bodyReceived;

            // octets encore disponibles dans le morceau reçu
            size_t available = data.size() - consumed;
            size_t count;

            // pour éviter de lire plus d'octets que nécessaire.
            if (remaining < available)
                count = remaining;
            else
                count = available;

            // ajoute count octets, à partir de la position consumed dans data.
            _request.appendBody(data, consumed, count);

            consumed += count;
            _bodyReceived += count;

            // Tous les octets attendus sont reçus, la requête est complète
            if (_bodyReceived == _contentLength)
            {
                _state = STATE_COMPLETE;
                return PARSE_COMPLETE;
            }

            continue;
        }

        // 4. CHUNK SIZE : Lire la taille du prochain chunk
        if (_state == STATE_CHUNK_SIZE)
        {
            bool complete = false;

            if (!readLine(data, consumed, 400, complete))
                return PARSE_ERROR;

            if (!complete)
                return PARSE_INCOMPLETE;

            std::string line;
            line.swap(_line);

            // Si n = 0 -> etat = STATE_TRAILERS
            // sinon etat = STATE_CHUNK_DATA
            // Si erreur ...
            if (!parseChunkSize(line))
            {
                if (_state != STATE_ERROR)
                    fail(400);
                return PARSE_ERROR;
            }

            continue;
        }

        // 5. CHUNK DATA : Lire les données du chunk
        if (_state == STATE_CHUNK_DATA)
        {
            size_t remaining = _chunkRemaining;
            size_t available = data.size() - consumed;
            size_t count;

            // pour éviter de lire plus d'octets que nécessaire.
            if (remaining < available)
                count = remaining;
            else
                count = available;

            _request.appendBody(data, consumed, count);

            consumed += count;
            _bodyReceived += count;
            _chunkRemaining -= count;

            if (_chunkRemaining == 0)
            {
                _state = STATE_CHUNK_CRLF;
                _chunkCrLfPosition = 0;
            }

            continue;
        }

        // 6. CHUNK CRLF : Vérifier le \r\n après le chunk
        if (_state == STATE_CHUNK_CRLF)
        {
            char expected;

            // Lorsqu'un chunk est entièrement reçu, le parseur attend le séparateur \r\n qui suit ses données.
            if (_chunkCrLfPosition == 0)
                expected = '\r';
            else
                expected = '\n';

            if (data[consumed++] != expected)
            {
                fail(400); // erreur HTTP 400 (Bad Request)
                return PARSE_ERROR;
            }

            ++_chunkCrLfPosition;

            if (_chunkCrLfPosition == 2)
            {
                _chunkCrLfPosition = 0;
                _state = STATE_CHUNK_SIZE;
            }

            continue;
        }

        // 7. TRAILERS : Lire les trailers éventuels et terminer la requête
        if (_state == STATE_TRAILERS)
        {
            bool complete = false;

            if (!readLine(data, consumed, 400, complete))
                return PARSE_ERROR;

            if (!complete)
                return PARSE_INCOMPLETE;

            std::string line;
            line.swap(_line);

            // Ligne vide : fin de la requête chunked
            if (line.empty())
            {
                _state = STATE_COMPLETE;
                return PARSE_COMPLETE;
            }

            if (!parseTrailer(line))
            {
                fail(400);
                return PARSE_ERROR;
            }

            continue;
        }

        // État inattendu
        fail(400);
        return PARSE_ERROR;
    }

    return PARSE_INCOMPLETE;
}
