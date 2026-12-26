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
}

std::string serializeResponse(const HttpResponse &response)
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
    }
}