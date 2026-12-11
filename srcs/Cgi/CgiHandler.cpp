// lance le script/binaire CGI, 
// gere les pipes de communication
// surveille l'etat du processus enfant
// et gere le timeout ou l'arret

#include "../../includes/CgiHandler.hpp"
#include "../../includes/CgiEnvironment.hpp"
#include "../../includes/CgiParseResponse.hpp"

#include <sstream>
#include <unistd.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/wait.h>
#include <signal.h>
#include <cerrno>
#include <cctype>
#include <sstream>

CgiHandler::CgiHandler()
    : _pid(-1),
      _inputFd(-1),
      _outputFd(-1),
      _bytesWritten(0),
      _startTime(0),
      _finished(false),
      _exitStatus(0),
      _exited(false),
      _timedOut(false),
      _failed(false)
{
}


bool CgiHandler::buildResponse(HttpResponse &response) const
{
    return CgiParseResponse::parse(_output, response);
}

void CgiHandler::closeFd(int &fd)
{
    if (fd != -1)
    {
        close(fd);
        fd = -1;
    }
}

// 2 pipe pour communiquer avec le processus enfant
bool CgiHandler::createPipes(int inputPipe[2], int outputPipe[2])
{
    inputPipe[0] = -1;
    inputPipe[1] = -1;
    outputPipe[0] = -1;
    outputPipe[1] = -1;

    if (pipe(inputPipe) == -1)
        return false;

    if (pipe(outputPipe) == -1)
    {
        closeFd(inputPipe[0]);
        closeFd(inputPipe[1]);
        return false;
    }

    if (!setCloseOnExec(inputPipe[0])
        || !setCloseOnExec(inputPipe[1])
        || !setCloseOnExec(outputPipe[0])
        || !setCloseOnExec(outputPipe[1]))
    {
        closeFd(inputPipe[0]);
        closeFd(inputPipe[1]);
        closeFd(outputPipe[0]);
        closeFd(outputPipe[1]);

        return false;
    }

    return true;
}

bool CgiHandler::setNonBlocking(int fd)
{
    if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1)
        return false;

    return true;
}

// executer par l'enfant
void CgiHandler::executeChild(int inputPipe[2], int outputPipe[2], const std::string &interpreter, const std::string &workingDirectory, std::vector<char *> &argv, std::vector<char *> &envp)
{
    // Remettre SIGPIPE a SIG_DFL
	if (signal(SIGPIPE, SIG_DFL) == SIG_ERR)
    	_exit(1);

    // Fermer les extremites inutilises des pipes
    closeFd(inputPipe[1]);
    closeFd(outputPipe[0]);

    // Rediriger l'entree standard inputPipe[0] vers STDIN_FILENO 
    if (dup2(inputPipe[0], STDIN_FILENO) == -1)
        _exit(1);
    // et la sortie standard outputPipe[1] vers STDOUT_FILENO
    if (dup2(outputPipe[1], STDOUT_FILENO) == -1)
        _exit(1);

    if (inputPipe[0] != STDIN_FILENO)
        closeFd(inputPipe[0]);

    if (outputPipe[1] != STDOUT_FILENO)
        closeFd(outputPipe[1]);

    // Changer de repertoire de travail
    // Le script est execute depuis son propre repertoire
    if (chdir(workingDirectory.c_str()) == -1)
        _exit(1);

    execve(interpreter.c_str(), &argv[0], &envp[0]);

    _exit(1);
}

// Transformer un chemin relatif en chemin absolu
// www/cgi-bin/hello.py -> /home/webserv/www/cgi-bin/hello.py
std::string CgiHandler::getAbsolutePath(const std::string &path)
{
    char cwd[PATH_MAX];

    if (path.empty())
        return "";

    if (path[0] == '/')
        return path;

    if (getcwd(cwd, sizeof(cwd)) == NULL)
        return "";
    return (std::string(cwd) + "/" + path);
}

bool CgiHandler::start(const HttpRequest &request, const Router::Result &route)
{
    // Empecher le lancement d'un CGI si l'objet est deja utilise ou si son traitement est déjà termine
    if (_pid != -1 || _exited || _finished)
    	return false;

    // Transformer le chemin du script en chemin absolu afin de pouvoir le retrouver même après un changement de répertoire
    std::string scriptPath = getAbsolutePath(route.filePath);

    // Determiner si le programme (executable binaire) doit être exécuté directement ou par l'intermédiaire d'un interpréteur (script cgi)
    // Executer directement scriptPath sinon route.cgiInterpreter
    bool direct = (route.cgiInterpreter == "direct");

    std::string interpreter;

    if (direct)
        interpreter = scriptPath;
    else
        interpreter = getAbsolutePath(route.cgiInterpreter);

    if (scriptPath.empty() || interpreter.empty())
        return false;

    // Extraire le répertoire dans lequel se trouve le script
    // scriptPath	        /www/cgi-bin/hello.py ou hello.cgi
    // workingDirectory	    /www/cgi-bin/
    std::string workingDirectory = scriptPath.substr(0, scriptPath.find_last_of('/') + 1);

    // Construire les variables d'environnement nécessaires au CGI
    std::vector<std::string> env = CgiEnvironment::buildEnvironment(request, route, scriptPath);
    for (std::size_t i = 0; i < env.size(); ++i)
    {
        if (env[i].compare(0, 16, "SCRIPT_FILENAME=") == 0)
            env[i] = "SCRIPT_FILENAME=" + scriptPath;
    }

    // Preparer les deux tableaux nécessaires à execve(fd, **args, **env) 
    std::vector<std::string> args;

    args.push_back(interpreter);

    if (!direct)
        args.push_back(scriptPath);
    
    // Construire args et envp
    std::vector<char *> argv = CgiEnvironment::toCharArray(args);
    std::vector<char *> envp = CgiEnvironment::toCharArray(env);

    _input = request.getBody(); // Stocker le corps de la requête dans _input,
    _output.clear();            // Vider le buffer de réception _output
    _bytesWritten = 0;          // Initialiser le compteur d'octets transmis

    // Créer les deux canaux de communication entre le serveur et le processus enfant.
    int inputPipe[2];
    int outputPipe[2];

    if (!createPipes(inputPipe, outputPipe))
        return false;

    // Rendre non bloquants les descripteurs utilisés par le processus parent
    // pour que webserv continue à traiter les autres clients pendant l'exécution du CGI
    if (!setNonBlocking(inputPipe[1]) || !setNonBlocking(outputPipe[0]))
    {
        closeFd(inputPipe[0]);
        closeFd(inputPipe[1]);
        closeFd(outputPipe[0]);
        closeFd(outputPipe[1]);
        return false;
    }

    // Créer le processus enfant
    _pid = fork();

    if (_pid == -1)
    {
        closeFd(inputPipe[0]);
        closeFd(inputPipe[1]);
        closeFd(outputPipe[0]);
        closeFd(outputPipe[1]);
        return false;
    }

    if (_pid == 0)
        executeChild(inputPipe, outputPipe, interpreter, workingDirectory, argv, envp);

    // Le parent ferme les extrémités des pipes dont il n'a pas besoin
    closeFd(inputPipe[0]);
    closeFd(outputPipe[1]);

    _inputFd = inputPipe[1];
    _outputFd = outputPipe[0];

    // Mémoriser l'heure de lancement du CGI 
    // afin de pouvoir contrôler sa durée d'exécution dans checkTimeout()
    _startTime = std::time(NULL);
    _finished = false;

    // Si le corps de la requête est vide, on ferme immédiatement le pipe d'entrée 
    // afin que le CGI ne reste pas en attente de données.
    if (_input.empty())
        closeFd(_inputFd);

    return true;
}

// Transmettre le corps de la requête HTTP au script CGI
// en ecrivant le corps _input sur _inputFd 
// et fermer _inputFd une fois tout ecrit
bool CgiHandler::writeInput()
{
    if (_inputFd == -1)
        return true;

    std::size_t remaining = _input.size() - _bytesWritten;

    if (remaining == 0)
    {
        closeFd(_inputFd);
        return true;
    }

    ssize_t written = write(_inputFd, _input.c_str() + _bytesWritten, remaining);

    /*if (written <= 0)
        return false;*/

    // garder la connexion ouverte qd wrtitten < 0
    // au lieu de tuer immediatement le CGI

    if (written < 0)
        return true;

    if (written == 0)
    {
        closeFd(_inputFd);
        return true;
    }

    _bytesWritten += static_cast<std::size_t>(written);

    if (_bytesWritten == _input.size())
        closeFd(_inputFd);

    return true;
}

// Récupère les données produites par le script CGI
// lit jusqua 8192 octets dans _output
bool CgiHandler::readOutput()
{
    if (_outputFd == -1)
        return true;

    char buffer[CGIOutputSize];

    ssize_t bytesRead = read(_outputFd, buffer, sizeof(buffer));

    if (bytesRead < 0)
        return false;

    if (bytesRead == 0)
    {
        closeFd(_outputFd);
        return true;
    }

    std::size_t count = static_cast<std::size_t>(bytesRead);

    if (count > MAX_CGI_OUTPUT - _output.size())
        return false;

    _output.append(buffer, count);

    return true;
}

int CgiHandler::getInputFd() const
{
    return _inputFd;
}

int CgiHandler::getOutputFd() const
{
    return _outputFd;
}

// surveille le processus enfant
// vérifie si le processus enfant est toujours en cours d'exécution
bool CgiHandler::checkProcess()
{
    if (_exited)                // Le processus enfant est terminé
    {
        if (_outputFd == -1)
            _finished = true;   // Le processus est terminé et sa sortie a été fermée

        return true;
    }

    if (_pid <= 0)
        return false;

    int status;

    pid_t result = waitpid(_pid, &status, WNOHANG);

    if (result == -1)
    {
        if (errno == EINTR)
            return true;

        if (errno == ECHILD)
        {
            _pid = -1;
            _exited = true;
            _failed = true;

            closeFd(_inputFd);
            closeFd(_outputFd);

            _finished = true; // le processus est sorti 
        }

        return false;
    }

    if (result == 0)
        return true;

    _exitStatus = status;
    _exited = true;
    _pid = -1;

    closeFd(_inputFd);

    if (_outputFd == -1)
        _finished = true; 

    return true;
}

// ferme les descripteurs et termine le processus enfant
void CgiHandler::terminate()
{
    closeFd(_inputFd);
    closeFd(_outputFd);

    if (_pid > 0)
        kill(_pid, SIGKILL);
}

// vérifier le temps écoulé
// compare std::difftime(now, _startTime) à CGI_TIMEOUT
bool CgiHandler::checkTimeout()
{
    if (_finished || _timedOut)
        return _timedOut;

    if (_pid <= 0 && !_exited)
        return false;

    std::time_t now = std::time(NULL);

    if (std::difftime(now, _startTime) >= CGI_TIMEOUT)
    {
        _timedOut = true;
        terminate();
    }

    return _timedOut;
}

bool CgiHandler::hasTimedOut() const
{
    return _timedOut;
}

// une erreur est survenue avant de terminer le CGI
void CgiHandler::fail()
{
    _failed = true;
    terminate();
}

bool CgiHandler::hasFailed() const
{
    return _failed;
}

bool CgiHandler::hasExited() const
{
    return _exited;
}

bool CgiHandler::isFinished() const
{
    return _finished;
}

// toutes les conditions de réussite sont réunies
bool CgiHandler::isSuccessful() const
{
    return _finished    // Traitement terminé
        && !_failed     // Aucune erreur signalée
        && !_timedOut   // Aucun timeout
        && WIFEXITED(_exitStatus)
        && WEXITSTATUS(_exitStatus) == 0;
}

// fermer le descripteur quand execve() réussi.
bool CgiHandler::setCloseOnExec(int fd)
{
    if (fcntl(fd, F_SETFD, FD_CLOEXEC) == -1)
        return false;

    return true;
}

const std::string &CgiHandler::getOutput() const
{
    return _output;
}

// Nettoyage des ressources
CgiHandler::~CgiHandler()
{
    terminate(); // ferme les fds et envoie SIGKILL si _pid > 0

    if (_pid > 0)
    {
        int status;

        // attend la fin du process enfant en gerant
        // EINTR pour eviter tt process zombie
        while (waitpid(_pid, &status, 0) == -1)
        {
            if (errno != EINTR)
                break;
        }

        _pid = -1;
    }
}

