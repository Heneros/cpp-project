#include <fcntl.h>

#include "../include/tcp_client.h"
#include "../include/common.h"
#include "../include/epoll.h"

TcpClient::TcpClient()
{
    _isConnected = false;
    _isClosed = false;
}

TcpClient::~TcpClient()
{
    close();
}

std::expected<void, std::string> TcpClient::connectTo(const std::string &address, int port)
{

    struct addrinfo hints{},
        *res = nullptr;

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    std::string port_str = std::to_string(port);
    int status = getaddrinfo(address.c_str(), port_str.c_str(), &hints, &res);

    if (status != 0)
    {
        return std::unexpected("Failed to resolve address: " + std::string(gai_strerror(status)));
    }

    _sockfd.set(socket(res->ai_family, res->ai_socktype, res->ai_protocol));
    if (_sockfd.get() == -1)
    {
        freeaddrinfo(res);
        return std::unexpected("Failed to create socket: " + std::string(strerror(errno)));
    }

    std::memcpy(&_server, res->ai_addr, res->ai_addrlen);
    _addressLength = res->ai_addrlen;
    freeaddrinfo(res);

    int flags = fcntl(_sockfd.get(), F_GETFL, 0);
    fcntl(_sockfd.get(), F_SETFL, flags | O_NONBLOCK);

    if (::connect(_sockfd.get(), (struct sockaddr *)&_server, _addressLength) == -1)
    {
        if (errno != EINPROGRESS)
        {
            return std::unexpected("Failure to connect: " + std::string(strerror(errno)));
        }
    }
    _isConnected = true;
    // startReceivingMessages();

    Epoll::GetInstance()->Join(_sockfd.get(), shared_from_this());
    return {};
}

void TcpClient::setAddress(const std::string &address, int port)
{
    struct addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_V4MAPPED | AI_ALL;
    std::string port_str = std::to_string(port);

    int status = getaddrinfo(address.c_str(), port_str.c_str(), &hints, &res);
    if (status != 0)
    {
        throw std::runtime_error("Failed to resolve address: " + std::string(gai_strerror(status)));
    }

    memset(&_server, 0, sizeof(_server));
    std::memcpy(&_server, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);
}

std::expected<void, std::string> TcpClient::sendMsg(const char *msg, size_t size)
{
    const size_t numBytesSent = send(_sockfd.get(), msg, size, 0);

    if (numBytesSent < 0)
    {
        return std::unexpected(strerror(errno));
    }
    else if (numBytesSent < size)
    {

        char errorMsg[100];
        sprintf(errorMsg, "Only %lu bytes out of %lu was sent to client", numBytesSent, size);
        return std::unexpected(errorMsg);
    }
    _actionsCount++;
    return {};
}

void TcpClient::publishServerDisconnected(const std::string &reason)
{
    std::lock_guard<std::mutex> lock(_subscribersMtx);
    for (const auto &subscriber : _subscibers)
        if (subscriber.disconnectionHandler)
            subscriber.disconnectionHandler(reason);
}

void TcpClient::publishServerMsg(std::shared_ptr<std::vector<char>> msg)
{
    std::lock_guard<std::mutex> lock(_subscribersMtx);
    for (const auto &subscriber : _subscibers)
    {
        if (subscriber.incomingPacketHandler)
        {
            subscriber.incomingPacketHandler(msg);
        }
    }
}

void TcpClient::OnRead(int sock_fd)

{
    char buffer[4096] = {0};

    ssize_t n = recv(sock_fd, buffer, sizeof(buffer) - 1, 0);
    if (n <= 0)
    {
        std::string reason = (n == 0) ? "Sever closed connection" : strerror(errno);
        _isConnected = false;
        publishServerDisconnected(reason);
        Epoll::GetInstance()->Leave(sock_fd);
        ::close(sock_fd);
        return;
    }
    _actionsCount++;
    std::cout << "[CLIENT] Action count: " << getActionsCount() << "\n";
    auto msg_ptr = std::make_shared<std::vector<char>>(buffer, buffer + n);
    publishServerMsg(msg_ptr);
}

void TcpClient::OnWrite(int sock_fd) {}
void TcpClient::OnClose(int sock_fd)
{
    _isConnected = false;
    ::close(sock_fd);
}

void TcpClient::subscribe(const client_observer_t &observer)
{
    // std::lock_guard<std::mutex> lock(_subscribersMtx);
    _subscibers.push_back(observer);
}

std::expected<void, std::string> TcpClient::close()
{
    if (_isClosed)
    {
        return std::unexpected("client is already closed");
    }

    // terminateReceiveThread();

    // const bool closeFailed = (::close(_sockfd.get()) == -1);
    if (_isConnected)
    {
        Epoll::GetInstance()->Leave(_sockfd.get());
        ::close(_sockfd.get());
        _isConnected = false;
        // return std::unexpected(strerror(errno));
    }
    _isClosed = true;
    return {};
}
