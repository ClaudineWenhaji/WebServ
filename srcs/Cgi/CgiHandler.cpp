#include "CgiHandler.hpp"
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

std::vector<std::string> CgiHandler::buildEnvironment(const HttpRequest &request, const Router::Result &route) const
{
    std::vector<std::string> env;

    std::ostringstream contentLength;
    std::ostringstream serverPort;

    contentLength << request.getBody().size();
    serverPort << route.serverPort;

    env.push_back("GATEWAY_INTERFACE=CGI/1.1");
    env.push_back("SERVER_PROTOCOL=" + request.getVersion());
    env.push_back("SERVER_PORT=" + serverPort.str());
    env.push_back("REQUEST_METHOD=" + request.getMethod());
    env.push_back("REQUEST_URI=" + request.getUri());
    env.push_back("QUERY_STRING=" + route.queryString);
    env.push_back("CONTENT_TYPE=" + request.getHeader("content-type"));
    env.push_back("CONTENT_LENGTH=" + contentLength.str());
    env.push_back("SCRIPT_FILENAME=" + route.filePath);
    std::string scriptName = route.scriptName;

    if (scriptName.empty())
    {
        scriptName = request.getUri().substr(0, request.getUri().find('?'));
    }

    env.push_back("SCRIPT_NAME=" + scriptName);
    env.push_back("PATH_INFO=" + route.pathInfo);
    env.push_back("REDIRECT_STATUS=200");

    const std::map<std::string, std::string> &headers = request.getHeaders();

    std::map<std::string, std::string>::const_iterator it;

    for (it = headers.begin(); it != headers.end(); ++it)
    {
        std::string name = lower(it->first);

        if (name == "content-type"
            || name == "content-length"
            || name == "connection"
            || name == "transfer-encoding"
            || name == "keep-alive"
            || name == "upgrade"
            || name == "trailer"
            || name == "te"
            || name == "proxy-connection"
            || name == "proxy")
        {
            continue;
        }

        env.push_back(toCgiHeaderName(name) + "=" + it->second);
    }

    return env;
}

// On a besoin d'un char*** pour execve()
std::vector<char *> CgiHandler::toCharArray(const std::vector<std::string> &values)
{
    std::vector<char *> result;

    for (std::size_t i = 0; i < values.size(); ++i)
        result.push_back(const_cast<char *>(values[i].c_str()));

    result.push_back(NULL);

    return result;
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

std::string CgiHandler::getAbsolutePath(const std::string &path)
{
    char cwd[PATH_MAX];

    if (path.empty())
        return "";

    if (path[0] == '/')
        return path;

    if (getcwd(cwd, sizeof(cwd)) == NULL)
        return "";

    return std::string(cwd) + "/" + path;
}

bool CgiHandler::start(const HttpRequest &request, const Router::Result &route)
{
    if (_pid != -1 || _exited || _finished)
    	return false;

    std::string scriptPath = getAbsolutePath(route.filePath);

    bool direct = (route.cgiInterpreter == "direct");

    std::string interpreter;

    if (direct)
        interpreter = scriptPath;
    else
        interpreter = getAbsolutePath(route.cgiInterpreter);

    if (scriptPath.empty() || interpreter.empty())
        return false;

    std::string workingDirectory = scriptPath.substr(0, scriptPath.find_last_of('/') + 1);

    std::vector<std::string> env = buildEnvironment(request, route);

    for (std::size_t i = 0; i < env.size(); ++i)
    {
        if (env[i].compare(0, 16, "SCRIPT_FILENAME=") == 0)
            env[i] = "SCRIPT_FILENAME=" + scriptPath;
    }

    std::vector<std::string> args;

    args.push_back(interpreter);

    if (!direct)
        args.push_back(scriptPath);

    std::vector<char *> argv = toCharArray(args);
    std::vector<char *> envp = toCharArray(env);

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

    if (written <= 0)
        return false;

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

std::string CgiHandler::trim(const std::string &value)
{
    std::size_t start =
        value.find_first_not_of(" \t");

    if (start == std::string::npos)
        return "";

    std::size_t end = value.find_last_not_of(" \t");

    return value.substr(start, end - start + 1);
}

std::string CgiHandler::lower(const std::string &value)
{
    std::string result = value;

    for (std::size_t i = 0; i < result.size(); ++i)
    {
        result[i] = std::tolower(static_cast<unsigned char>(result[i]));
    }

    return result;
}

bool CgiHandler::validHeaderName(const std::string &name)
{
    if (name.empty())
        return false;

    for (std::size_t i = 0; i < name.size(); ++i)
    {
        unsigned char c = static_cast<unsigned char>(name[i]);

        if (c >= 'a' && c <= 'z')
            continue;

        if (c >= 'A' && c <= 'Z')
            continue;

        if (c >= '0' && c <= '9')
            continue;

        if (std::string("!#$%&'*+-.^_`|~")
            .find(c) != std::string::npos)
            continue;

        return false;
    }

    return true;
}

// transforme la sortie CGI en HttpResponse
bool CgiHandler::buildResponse(HttpResponse &response) const
{
    std::size_t separator = _output.find("\r\n\r\n");
    std::size_t separatorSize = 4;

    std::size_t lfSeparator = _output.find("\n\n");

    if (lfSeparator != std::string::npos && (separator == std::string::npos
        || lfSeparator < separator))
    {
        separator = lfSeparator;
        separatorSize = 2;
    }

    if (separator == std::string::npos)
        return false;

    std::string headers = _output.substr(0, separator);

    std::string body = _output.substr(separator + separatorSize);

    std::istringstream stream(headers);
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
            if (hasStatus)
                return false;

            if (value.size() < 3)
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

    if (!hasContentType && !body.empty())
        return false;

    if (!hasContentType && !hasLocation && statusCode != 204 && statusCode != 304)
        return false;

    if (statusCode == 204 || statusCode == 304)
        body.clear();

    response.setStatusCode(statusCode);
    response.setBody(body);

    return true;
}

std::string CgiHandler::toCgiHeaderName(const std::string &name)
{
    std::string result = "HTTP_";

    for (std::size_t i = 0; i < name.size(); ++i)
    {
        if (name[i] == '-')
            result += '_';
        else
            result += static_cast<char>(std::toupper(static_cast<unsigned char>(name[i])));
    }

    return result;
}
