#include "../../includes/CgiHandler.hpp"
#include "../../includes/CgiEnvironment.hpp"
#include "../../includes/CgiResponseParser.hpp"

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

CgiHandler::~CgiHandler()
{
    terminate();

    if (_pid > 0)
    {
        int status;

        while (waitpid(_pid, &status, 0) == -1)
        {
            if (errno != EINTR)
                break;
        }

        _pid = -1;
    }
}

bool CgiHandler::buildResponse(HttpResponse &response) const
{
    return CgiResponseParser::parse(_output, response);
}

void CgiHandler::closeFd(int &fd)
{
    if (fd != -1)
    {
        close(fd);
        fd = -1;
    }
}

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

void CgiHandler::executeChild(int inputPipe[2], int outputPipe[2], const std::string &interpreter, const std::string &workingDirectory, std::vector<char *> &argv, std::vector<char *> &envp)
{
	if (signal(SIGPIPE, SIG_DFL) == SIG_ERR)
    	_exit(1);

    closeFd(inputPipe[1]);
    closeFd(outputPipe[0]);

    if (dup2(inputPipe[0], STDIN_FILENO) == -1)
        _exit(1);

    if (dup2(outputPipe[1], STDOUT_FILENO) == -1)
        _exit(1);

    if (inputPipe[0] != STDIN_FILENO)
        closeFd(inputPipe[0]);

    if (outputPipe[1] != STDOUT_FILENO)
        closeFd(outputPipe[1]);

    if (chdir(workingDirectory.c_str()) == -1)
        _exit(1);

    execve(interpreter.c_str(), &argv[0], &envp[0]);

    _exit(1);
}

bool CgiHandler::start(const HttpRequest &request, const Router::Result &route)
{
    if (_pid != -1 || _exited || _finished)
    	return false;

    std::string scriptPath = CgiEnvironment::getAbsolutePath(route.filePath);

    bool direct = (route.cgiInterpreter == "direct");

    std::string interpreter;

    if (direct)
        interpreter = scriptPath;
    else
        interpreter = CgiEnvironment::getAbsolutePath(route.cgiInterpreter);

    if (scriptPath.empty() || interpreter.empty())
        return false;

    std::string workingDirectory = scriptPath.substr(0, scriptPath.find_last_of('/') + 1);

    std::vector<std::string> env = CgiEnvironment::buildEnvironment(request, route, scriptPath);

    for (std::size_t i = 0; i < env.size(); ++i)
    {
        if (env[i].compare(0, 16, "SCRIPT_FILENAME=") == 0)
            env[i] = "SCRIPT_FILENAME=" + scriptPath;
    }

    std::vector<std::string> args;

    args.push_back(interpreter);

    if (!direct)
        args.push_back(scriptPath);

    std::vector<char *> argv = CgiEnvironment::toCharArray(args);
    std::vector<char *> envp = CgiEnvironment::toCharArray(env);

    _input = request.getBody();
    _output.clear();
    _bytesWritten = 0;

    int inputPipe[2];
    int outputPipe[2];

    if (!createPipes(inputPipe, outputPipe))
        return false;

    if (!setNonBlocking(inputPipe[1]) || !setNonBlocking(outputPipe[0]))
    {
        closeFd(inputPipe[0]);
        closeFd(inputPipe[1]);
        closeFd(outputPipe[0]);
        closeFd(outputPipe[1]);
        return false;
    }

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

    closeFd(inputPipe[0]);
    closeFd(outputPipe[1]);

    _inputFd = inputPipe[1];
    _outputFd = outputPipe[0];
    _startTime = std::time(NULL);
    _finished = false;

    if (_input.empty())
        closeFd(_inputFd);

    return true;
}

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

bool CgiHandler::readOutput()
{
    if (_outputFd == -1)
        return true;

    char buffer[8192];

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
bool CgiHandler::checkProcess()
{
    if (_exited)
    {
        if (_outputFd == -1)
            _finished = true;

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

            _finished = true;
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

bool CgiHandler::hasExited() const
{
    return _exited;
}

bool CgiHandler::isFinished() const
{
    return _finished;
}

void CgiHandler::terminate()
{
    closeFd(_inputFd);
    closeFd(_outputFd);

    if (_pid > 0)
        kill(_pid, SIGKILL);
}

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

void CgiHandler::fail()
{
    _failed = true;
    terminate();
}

bool CgiHandler::hasFailed() const
{
    return _failed;
}

bool CgiHandler::isSuccessful() const
{
    return _finished
        && !_failed
        && !_timedOut
        && WIFEXITED(_exitStatus)
        && WEXITSTATUS(_exitStatus) == 0;
}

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

