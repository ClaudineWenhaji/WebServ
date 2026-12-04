/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   HttpParser.hpp                                     :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: rhorace <rhorace@student.42paris.fr>       +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 08:19:45 by rhorace           #+#    #+#             */
/*   Updated: 2026/11/17 15:41:26 by rhorace          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef HTTPPARSER_HPP
#define HTTPPARSER_HPP

#include "HttpRequest.hpp"
#include <cstddef>
#include <string>

// Parser la requête HTTP
class HttpParser
{
    public:
        enum ParseResult {
            PARSE_INCOMPLETE, // Il manque des données
            PARSE_COMPLETE, // La requête est complète
            PARSE_ERROR, // La requête contient une erreur
            PARSE_HEADERS_COMPLETE // Les headers sont terminés, le serveur doit sélectionner sa configuration
        };
        enum State {
            STATE_REQUEST_LINE, STATE_HEADERS, STATE_BODY,
            STATE_CHUNK_SIZE, STATE_CHUNK_DATA, STATE_CHUNK_CRLF,
            STATE_TRAILERS, STATE_COMPLETE, STATE_ERROR
        };

    private:
        HttpRequest     _request;
        State           _state;
        std::string     _line;
        size_t          _bodyReceived;
        size_t          _contentLength;
        size_t          _chunkRemaining;
        size_t          _maxBodySize;
        unsigned int    _chunkCrLfPosition;
        bool            _hasContentLength;
        bool            _chunked;
        int             _errorCode;

        void fail(int status);
        bool readLine(const std::string &data, size_t &position, int limitStatus, bool &complete);
        bool parseRequestLine(const std::string &line);
        bool parseHeader(const std::string &line);
        bool parseContentLength(const std::string &value);
        bool parseChunkSize(const std::string &line);
        bool parseTrailer(const std::string &line);
        bool finishHeaders();
        void clearRequest();

    public:
        HttpParser();
        ParseResult feed(const std::string &data, size_t &consumed);
        void nextRequest();
        void reset();
        void setMaxBodySize(size_t size);
        const HttpRequest &getRequest() const;
        State getState() const;
        int getErrorCode() const;
};

#endif
