
#include <filesystem>
#include <string_view>
#include <algorithm>

#include "../include/routes.h"

#include "../include//file.h"
#include "../include/gzip.h"
#include "../include/log.h"

namespace
{
    std::string_view getMimeType(std::string_view filename)
    {
        if (filename.ends_with(".html") || filename.ends_with(".htm"))
            return "text/html";
        if (filename.ends_with(".txt"))
            return "text/plain";
        if (filename.ends_with(".json"))
            return "application/json";
        if (filename.ends_with(".css"))
            return "text/css";
        if (filename.ends_with(".js"))
            return "application/javascript";
        if (filename.ends_with(".png"))
            return "image/png";
        if (filename.ends_with(".jpg") || filename.ends_with(".jpeg"))
            return "image/jpeg";
        if (filename.ends_with(".gif"))
            return "image/gif";
        return "application/octet-stream";
    }

    bool isPathSafe(const std::string &directory, const std::string &filename)
    {
        try
        {
            std::filesystem::path base_dir = std::filesystem::weakly_canonical(directory);
            std::filesystem::path target_path = std::filesystem::weakly_canonical(std::filesystem::path(directory) / filename);

            std::string base_str = base_dir.string();
            std::string target_str = target_path.string();
            if (!base_str.ends_with('/'))
            {
                base_str += '/';
            }
            return target_str.find(base_str) == 0;
        }
        catch (const std::filesystem::filesystem_error &)
        {

            LOG_ERROR("path not safe");
            return false;
        }
    }
    void setCommonHeaders(HttpResponse &response, bool shouldClose)
    {
        if (shouldClose)
        {
            response.headers["Connection"] = "close";
        }
        else
        {
            response.headers["Connection"] = "keep-alive";
        }

        response.headers["Content-Length"] = std::to_string(response.body.size());
    }
}

HttpResponse handleRoot(bool shouldClose)
{
    HttpResponse response;
    response.version = "HTTP/1.1";
    response.statusCode = 200;
    response.statusMessage = "OK";
    response.body = "";

    setCommonHeaders(response, shouldClose);
    return response;
}
HttpResponse handleGetFile(const HttpRequest &request, const std::string &directory, bool shouldClose)
{
    HttpResponse response;
    response.version = "HTTP/1.1";

    constexpr std::string_view files_prefix = "/files/";
    std::string_view path_view(request.path);

    if (path_view.length() <= files_prefix.length())
    {
        return handleNotFound(shouldClose);
    }
    std::string filename = std::string(path_view.substr(files_prefix.length()));
    if (!isPathSafe(directory, filename))
    {
        response.statusCode = 403;
        response.statusMessage = "Forbidden";
        response.headers["Content-Type"] = "text/plain";
        response.body = "Access denied due to security policy.";
        setCommonHeaders(response, shouldClose);
        return response;
    }

    std::string fullPath = directory + filename;

    if (readFile(fullPath, response.body))
    {
        response.statusCode = 200;
        response.statusMessage = "OK";
        response.headers["Content-Type"] = std::string(getMimeType(filename));
    }
    else
    {
        response.statusCode = 404;
        response.statusMessage = "Not Found";
        response.headers["Content-Type"] = "text/plain";
        response.body = "File not found.";
    }

    setCommonHeaders(response, shouldClose);
    return response;
}
HttpResponse handleEcho(const HttpRequest &request, bool shouldClose)
{
    HttpResponse response;
    response.version = "HTTP/1.1";
    response.statusCode = 200;
    response.statusMessage = "OK";
    response.headers["Content-Type"] = "text/plain";

    constexpr std::string_view echo_prefix = "/echo/";
    std::string_view path_view(request.path);

    std::string body_to_send;
    if (path_view.length() > echo_prefix.length())
    {
        body_to_send = std::string(path_view.substr(echo_prefix.length()));
    }

    const auto accept_encoding = request.headers.find("Accept-Encoding");
    if (accept_encoding != request.headers.end() && accept_encoding->second.find("gzip") != std::string::npos)
    {
        try
        {
            response.headers["Content-Encoding"] = "gzip";
            // response.body = gzipCompress(body_to_send);
        }
        catch (const std::exception &)
        {
            response.body = std::move(body_to_send);
        }
    }
    else
    {
        response.body = std::move(body_to_send);
    }

    setCommonHeaders(response, shouldClose);
    return response;
}

HttpResponse handleUserAgent(const HttpRequest &request, bool shouldClose)
{
    HttpResponse response;
    response.version = "HTTP/1.1";
    response.statusCode = 200;
    response.statusMessage = "OK";
    response.headers["Content-Type"] = "text/plain";

    const auto ua_header = request.headers.find("User-Agent");
    if (ua_header != request.headers.end())
    {
        response.body = ua_header->second;
    }

    setCommonHeaders(response, shouldClose);
    return response;
}
HttpResponse handlePostFile(const HttpRequest &request, const std::string &directory, bool shouldClose)
{
    HttpResponse response;
    response.version = "HTTP/1.1";
    constexpr size_t MAX_UPLOAD_SIZE = 10 * 1024 * 1024;
    if (request.body.size() > MAX_UPLOAD_SIZE)
    {
        response.statusCode = 413;
        response.statusMessage = "Payload Too Large";
        response.headers["Content-Type"] = "text/plain";
        response.body = "File size exceeds the 10MB limit.";
        setCommonHeaders(response, shouldClose);
        return response;
    }

    constexpr std::string_view files_prefix = "/files/";
    std::string_view path_view(request.path);

    if (path_view.length() <= files_prefix.length())
    {
        return handleNotFound(shouldClose);
    }

    std::string filename = std::string(path_view.substr(files_prefix.length()));
    if (!isPathSafe(directory, filename))
    {
        response.statusCode = 403;
        response.statusMessage = "Forbidden";
        response.headers["Content-Type"] = "text/plain";
        response.body = "Access denied due to security policy.";
        setCommonHeaders(response, shouldClose);
        return response;
    }

    std::string fullPath = directory + filename;
    if (readFile(fullPath, response.body))
    {
        response.statusCode = 200;
        response.statusMessage = "OK";
        response.headers["Content-Type"] = std::string(getMimeType(filename));
    }
    else
    {
        response.statusCode = 404;
        response.statusMessage = "Not Found";
        response.headers["Content-Type"] = "text/plain";
        response.body = "File not found.";
    }

    setCommonHeaders(response, shouldClose);
    return response;
}

HttpResponse handleNotFound(bool shouldClose)
{
    HttpResponse response;
    response.version = "HTTP/1.1";
    response.statusCode = 404;
    response.statusMessage = "Not Found";
    response.headers["Content-Type"] = "text/plain";
    response.body = "404 Not Found";

    setCommonHeaders(response, shouldClose);
    return response;
}
