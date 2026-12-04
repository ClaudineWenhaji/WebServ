#ifndef CGI_HANDLER_HPP
#define CGI_HANDLER_HPP

#include <string>
#include <ctime>
#include <cstddef>
#include <sys/types.h>
#include <vector>
#include "HttpRequest.hpp"
#include "Router.hpp"
#include "HttpResponse.hpp"

// Exécuter le script et récupérer sa sortie
class CgiHandler
{
    private:
        pid_t           _pid; // Identifiant du processus enfant
        int             _inputFd; // Écriture vers le CGI
        int             _outputFd; // Lecture depuis le CGI
        std::string     _input; // Body à transmettre
        std::string     _output; // Résultat du CGI
        std::size_t     _bytesWritten; // Nombre d'octets transmis
        std::time_t     _startTime; // Heure de lancement du CGI
        bool            _finished; // le processus a été récupéré et son pipe de sortie a été entièrement lu
		int    			_exitStatus;
		bool    		_exited; // le processus enfant a été récupéré
		static const int CGI_TIMEOUT = 5;
		static const std::size_t MAX_CGI_OUTPUT = 10 * 1024 * 1024; // 10 Mio
		bool			 _timedOut;
		bool 			_failed; // mémoriser les éventuelles erreurs de lecture ou d'écriture.

        CgiHandler(const CgiHandler &other);
        CgiHandler &operator=(const CgiHandler &other);
		static std::vector<char *> toCharArray(const std::vector<std::string> &values); // On a besoin d'un char*** pour execve()
		static void closeFd(int &fd);
		static bool createPipes(int inputPipe[2], int outputPipe[2]);
		static bool setNonBlocking(int fd);
		static void executeChild(int inputPipe[2], int outputPipe[2], const std::string &interpreter, const std::string &workingDirectory, std::vector<char *> &argv, std::vector<char *> &envp);
		static std::string getAbsolutePath(const std::string &path);
		static bool setCloseOnExec(int fd);

		static std::string trim(const std::string &value);
		static std::string lower(const std::string &value);
		static std::string toCgiHeaderName(const std::string &name);
		static bool validHeaderName(const std::string &name);

    public:
        CgiHandler();
        ~CgiHandler();
		std::vector<std::string> buildEnvironment(const HttpRequest &request, const Router::Result &route) const;
		bool start(const HttpRequest &request, const Router::Result &route);

		bool writeInput(); // transmettre le body HTTP au CGI.
		bool readOutput(); // récupérer le résultat produit par le CGI.

		int getInputFd() const;
		int getOutputFd() const;

		bool checkProcess(); // surveille le processus enfant

		bool hasExited() const;
		bool isFinished() const;
		bool isSuccessful() const;

		bool checkTimeout();
		bool hasTimedOut() const;
		void terminate();

		void fail();
		bool hasFailed() const;

		const std::string &getOutput() const;

		bool buildResponse(HttpResponse &response) const; // transforme la sortie CGI en HttpResponse
};

#endif
