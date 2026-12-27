#include <openssl/ssl.h>
#include <openssl/err.h>
#include <iostream>
#include <unistd.h>
#include <sstream>
#include <sys/socket.h>
#include <cctype>
#include <stdexcept>
#include <algorithm>

#include "routes.h"
#include "http.h"
#include "http_types.h"
#include "log.h"

namespace
{
    std::string toLower(std::string str)
    {
        std::transform(str.begin(), str.end(), str.begin(), [](unsigned char c)
                       { return std::tolower(c); });
        return str;
    }
    std::string::size_type findCaseInsensitive(const std::string &str, const std::string &substr)
    {
        auto it = std::search(str.begin(), str.end(), substr.begin(), substr.end(), [](unsigned char ch1, unsigned char ch2)
                              { return std::tolower(ch1) == std::tolower(ch2); });
        return (it == str.end()) ? std::string::npos : std::distance(str.begin(), it);
    };

    struct ClientGuard
    {
        SSL *ssl;
        int fd;
        ~ClientGuard()
        {
            if (ssl != nullptr)
            {
                SSL_shutdown(ssl);
                SSL_free(ssl);
            }

            if (fd >= 0)
            {
                close(fd);
            }
        }
    };
}

std::string
serializeResponse(const HttpResponse &response)
{
    std::string raw;
    raw.reserve(
        response.version.size() + 3 + 10 + response.statusMessage.size() + 2 +
        (response.headers.size() * 32) + 2 + response.body.size());

    raw += response.version;
    raw += ' ';
    raw += std::to_string(response.statusCode);
    raw += ' ';
    raw += response.statusMessage;
    raw += "\r\n";

    for (const auto &[key, value] : response.headers)
    {
        raw += key;
        raw += ": ";
        raw += value;
        raw += "\r\n";
    }
    raw += "\r\n";
    raw += response.body;

    return raw;
}

HttpRequest parseRequest(const std::string &request)
{
    HttpRequest parsedRequest;

    std::size_t requestLineEnd = request.find("\r\n");

    if (requestLineEnd == std::string::npos)
    {
        return parsedRequest;
    }

    std::string requestLine = request.substr(0, requestLineEnd);

    std::istringstream requestLineStream(requestLine);

    requestLineStream >> parsedRequest.method >> parsedRequest.path >> parsedRequest.version;

    std::size_t headersStart = requestLineEnd + 2;
    std::size_t bodyStart = request.find("\r\n\r\n");
    std::size_t headersEnd = (bodyStart == std::string::npos) ? request.size() : bodyStart;

    std::size_t currentPosition = headersStart;

    while (currentPosition < headersEnd)
    {
        std::size_t nextLineEnd = request.find("\r\n", currentPosition);
        if (nextLineEnd == std::string::npos || nextLineEnd > headersEnd)
        {
            nextLineEnd = headersEnd;
        }
        std::string headerLine = request.substr(currentPosition, nextLineEnd - currentPosition);
        if (headerLine.empty())
            break;
        std::size_t colonPosition = headerLine.find(':');
        if (colonPosition != std::string::npos)
        {
            std::string headerKey = toLower(headerLine.substr(0, colonPosition));

            std::size_t valueStart = colonPosition + 1;
            while (valueStart < headerLine.size() && std::isspace(static_cast<unsigned char>(headerLine[valueStart])))
            {
                valueStart++;
            }
            std::string headerValue = headerLine.substr(valueStart);

            parsedRequest.headers[headerKey] = headerValue;
        }
        currentPosition = nextLineEnd + 2;
    }
    if (bodyStart != std::string::npos)
    {
        parsedRequest.body = request.substr(bodyStart + 4);
    }
    return parsedRequest;
}

HttpResponse buildResponse(const HttpRequest &request, const std::string &directory, bool shouldClose)
{
    if (request.path == "/")
        return handleRoot(shouldClose);

    if (request.method == "GET" && request.path.rfind("/echo/", 0) == 0)
        return handleEcho(request, shouldClose);

    if (request.method == "GET" && request.path == "/user-agent")
        return handleUserAgent(request, shouldClose);

    if (request.method == "GET" && request.path.rfind("/files/", 0) == 0)
        return handleGetFile(request, directory, shouldClose);

    if (request.method == "POST" && request.path.rfind("/files/", 0) == 0)
        return handlePostFile(request, directory, shouldClose);

    return handleNotFound(shouldClose);
}

bool tryExtractCompleteRequest(std::string &receiveBuffer, std::string &request)
{
    std::size_t requestEnd = receiveBuffer.find("\r\n\r\n");
    if (requestEnd == std::string::npos)
    {
        return false;
    }
    std::size_t contentLength = 0;

    std::size_t contentLengthPos = findCaseInsensitive(receiveBuffer, "content-length:");

    if (contentLengthPos != std::string::npos && contentLengthPos < requestEnd)
    {
        std::size_t valueStart = contentLengthPos + 15;
        std::size_t valueEnd = receiveBuffer.find("\r\n", valueStart);

        if (valueEnd != std::string::npos)
        {
            try
            {
                contentLength = std::stoul(receiveBuffer.substr(valueStart, valueEnd - valueStart));
                constexpr std::size_t MAX_BODY_SIZE = 50 * 1024 * 1024;
                if (contentLength > MAX_BODY_SIZE)
                {
                    return false;
                }
            }
            catch (const std::exception &)
            {
                return false;
            }
        }
    }
    std::size_t totalRequestSize = requestEnd + 4 + contentLength;
    if (receiveBuffer.size() < totalRequestSize)
    {
        return false;
    }
    request = receiveBuffer.substr(0, totalRequestSize);
    receiveBuffer.erase(0, totalRequestSize);

    return true;
}


/// ws
void wthread_handleClient(int client_fd, SSL *ssl, const std::string &directory)
{
    ClientGuard guard{ssl, client_fd};

    // std::cout << "Worker thread started for client FD: " << client_fd << "\n";
    LOG_DEBUG("Worker thread started for client FD: ", client_fd);

    int accept_result;

    while ((accept_result = SSL_accept(ssl)) <= 0)
    {
        int err = SSL_get_error(ssl, accept_result);
        if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE)
        {
            continue;
        }
        // std::cerr << "TLS handshake failed on FD " << client_fd << ", error: " << err << "\n";
        LOG_ERROR("TLS handshake failed on FD,  ERROR  ", client_fd, err);
        return;
    }

    std::cout << "TLS handshake successful for client FD: " << client_fd << "\n";
    std::string receiveBuffer;
    bool terminateConnection = false;

    while (!terminateConnection)
    {
        char buffer[4096];
        int bytes_read = SSL_read(ssl, buffer, sizeof(buffer));
        if (bytes_read > 0)
        {
            receiveBuffer.append(buffer, bytes_read);
        }
        else
        {
            int ssl_error = SSL_get_error(ssl, bytes_read);
            if (ssl_error == SSL_ERROR_ZERO_RETURN)
            {
                std::cout << "TLS connection closed cleanly by client FD: " << client_fd << "\n";
            }
            else if (ssl_error == SSL_ERROR_WANT_READ)
            {
                continue;
            }
            else
            {
                std::cerr << "SSL_read failed on FD " << client_fd << ", error: " << ssl_error << "\n";
            }
            break;
        }

        while (true)
        {
            std::string request;
            if (!tryExtractCompleteRequest(receiveBuffer, request))
            {
                break;
            }

            HttpRequest parsedRequest = parseRequest(request);
            // if (isWebSocketUpgrade(parsedRequest))
            // {
            //     HttpResponse response = buildWebSocketHandshakeResponse(parsedRequest);
            //     std::string raw = serializeResponse(response);
            //     size_t totalSent = 0;
            //     while (totalSent < raw.size())
            //     {
            //         int bytesSent = SSL_write(ssl, raw.data() + totalSent, raw.size() - totalSent);
            //     }
            // }
        }
    }
}

