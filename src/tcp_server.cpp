
#include <functional>
#include <thread>
#include <algorithm>

#include <netdb.h>
#include <arpa/inet.h>
#include <fcntl.h>

#include "../include/client.h"
#include "../include/tcp_server.h"
#include "../include/common.h"
#include "../include/epoll.h"
#include "../include/log.h"

TcpServer::TcpServer()
{

    _subscribers.reserve(10);
    _clients.reserve(10);
    _stopRemoveClientsTask = false;
}

TcpServer::~TcpServer()
{
    close();
}

void TcpServer::subscribe(const server_observer_t &observer)
{
    // std::lock_guard<std::mutex> lock(_subscribersMtx);
    _subscribers.push_back(observer);
}

void TcpServer::printClients()
{
    // std::lock_guard<std::mutex> lock(_clientsMtx);
    if (_clients.empty())
    {
        std::cout << "no connected clients\n";
        return;
    }

    for (const auto &[fd, client] : _clients)
    {
        client->print();
    }
}

std::expected<void, std::string> TcpServer::deleteClient(const std::string &clientIp)
{
    try
    {
        auto client = findClientByIp(clientIp);

        if (!client.has_value())
        {
            return std::unexpected("Client not found");
        }
        int fd = client.value()->Sock();
        LOG_INFO("Manually deleting client %s (fd=%d)", clientIp.c_str(), fd);
        Epoll::GetInstance()->Leave(fd);

        client.value()->close();
        _clients.erase(fd);

        return {};
    }
    catch (const std::runtime_error &error)
    {
        LOG_ERROR("Error deleting client %s: %s", clientIp.c_str(), error.what());
        return std::unexpected(error.what());
    }
}

void TcpServer::bindAddress(int port)
{
    struct addrinfo hints{}, *res = nullptr, *p = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    std::string port_str = std::to_string(port);
    int status = getaddrinfo(nullptr, port_str.c_str(), &hints, &res);

    if (status != 0)
    {
        perror("bind failed");
        throw std::runtime_error(std::string("getaddrinfo failed: ") + gai_strerror(status));
    }

    int sockfd = -1;
    for (p = res; p != nullptr; p = p->ai_next)
    {
        sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sockfd == -1)
            continue;

        int option = 1;
        setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));

        if (bind(sockfd, p->ai_addr, p->ai_addrlen) == 0)
        {
            _sockfd.set(sockfd);
            std::memcpy(&_serverAddress, p->ai_addr, p->ai_addrlen);
            _serverAddressLength = p->ai_addrlen;
            break;
        }

        ::close(sockfd);
        sockfd = -1;
    }
    freeaddrinfo(res);

    if (sockfd == -1)
    {
        perror("sockfd bind failed");
        throw std::runtime_error("bind failed on all available addresses");
    }
}

void TcpServer::listenToClients(int maxNumOfClients)
{

    const int clientsQueueSize = maxNumOfClients;
    const bool listenFailed = (listen(_sockfd.get(), clientsQueueSize) == -1);
    if (listenFailed)
    {
        throw std::runtime_error(strerror(errno));
    }
}

std::expected<void, std::string> TcpServer::start(int port, int maxNumOfClients)
{
    try
    {
        bindAddress(port);
        listenToClients(maxNumOfClients);
        LOG_INFO("Attempting to load TLS context (fd.crt and fdd.key)...");

        _tls = std::make_unique<tls::Context>("fd.crt", "fdd.key");
        LOG_INFO("SUCCESS: TLS context loaded!");

        int flags = ::fcntl(_sockfd.get(), F_GETFL, 0);
        ::fcntl(_sockfd.get(), F_SETFL, flags | O_NONBLOCK);

        Epoll::GetInstance()->Join(_sockfd.get(), shared_from_this());

        LOG_INFO("Server successfully started and listening on port %d", port);
    }
    catch (const std::runtime_error &error)
    {

        LOG_ERROR("TLS Init failed: %s", error.what());
        return std::unexpected(error.what());
    }
    return {};
}

std::expected<void, std::string> TcpServer::close()
{
    for (auto &[fd, client] : _clients)
    {
        Epoll::GetInstance()->Leave(fd);
        client->close();
    }
    _clients.clear();
    if (_sockfd.get() >= 0)
    {
        Epoll::GetInstance()->Leave(_sockfd.get());
        if (::close(_sockfd.get()) == -1)
        {
            return std::unexpected(std::string(strerror(errno)));
        }
    }
    return {};
}

void TcpServer::initializeSocket()
{
    //_sockfd.set(socket(AF_INET, SOCK_STREAM, 0));
    _sockfd.set(socket(AF_INET6, SOCK_STREAM, 0));
    const bool socketFailed = (_sockfd.get() == -1);
    if (socketFailed)
    {
        throw std::runtime_error(strerror(errno));
    }
    const int option = 1;
    setsockopt(_sockfd.get(), SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));
}

void TcpServer::terminateDeadClientsRemover()
{
    if (_clientsRemoverThread)
    {
        _stopRemoveClientsTask = true;
        _clientsRemoverThread->join();
        // delete _clientsRemoverThread;
        _clientsRemoverThread = nullptr;
    }
}

void TcpServer::publishClientMsg(const Client &client, const char *msg, size_t msgSize)
{
    for (const server_observer_t &subscriber : _subscribers)
    {
        if (subscriber.wantedIP == client.getIp() || subscriber.wantedIP.empty())
        {
            if (subscriber.incomingPacketHandler)
            {
                subscriber.incomingPacketHandler(client.getIp(), msg, msgSize);
            }
        }
    }
}

void TcpServer::clientEventHandler(const Client &client, ClientEvent event, const std::string &msg)
{
    switch (event)
    {
    case ClientEvent::DISCONNECTED:
    {
        publishClientDisconnected(client.getIp(), msg);
        break;
    }
    case ClientEvent::INCOMING_MSG:
    {
        publishClientMsg(client, msg.c_str(), msg.size());
        break;
    }
    }
}
void TcpServer::publishClientDisconnected(const std::string &clientIP, const std::string &clientMsg)
{

    for (const server_observer_t &subscriber : _subscribers)
    {
        if (subscriber.wantedIP == clientIP)
        {
            if (subscriber.disconnectionHandler)
            {
                subscriber.disconnectionHandler(clientIP, clientMsg);
            }
        }
    }
}

void TcpServer::OnAccept(int listen_sock)
{
    struct sockaddr_storage client_addr;
    socklen_t client_len = sizeof(client_addr);

    int new_fd = ::accept(listen_sock, (struct sockaddr *)&client_addr, &client_len);
    if (new_fd == -1)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK)
        {
            return;
        }
        LOG_ERROR("accept failed: %s", strerror(errno));
        return;
    }

    char ipStr[INET6_ADDRSTRLEN];
    std::string clientIp;
    logging::Scope ctx(new_fd, clientIp.c_str());
    if (client_addr.ss_family == AF_INET)
    {
        struct sockaddr_in *ipv4_addr = (struct sockaddr_in *)&client_addr;
        inet_ntop(AF_INET, &ipv4_addr->sin_addr, ipStr, sizeof(ipStr));
        clientIp = ipStr;
    }
    else if (client_addr.ss_family == AF_INET6)
    {
        struct sockaddr_in6 *ipv6_addr = (struct sockaddr_in6 *)&client_addr;
        if (IN6_IS_ADDR_V4MAPPED(&ipv6_addr->sin6_addr))
        {
            struct in_addr ipv4_addr;
            std::memcpy(&ipv4_addr, &ipv6_addr->sin6_addr.s6_addr[12], 4);
            inet_ntop(AF_INET, &ipv4_addr, ipStr, sizeof(ipStr));
        }
        else
        {
            inet_ntop(AF_INET6, &ipv6_addr->sin6_addr, ipStr, sizeof(ipStr));
        }
        clientIp = ipStr;
    }
    auto newClient = std::make_shared<Client>(new_fd);
    newClient->setIp(clientIp);

    using namespace std::placeholders;
    newClient->setEventHandler(std::bind(&TcpServer::clientEventHandler, this, _1, _2, _3));

    if (_tls)
    {
        newClient->EnableTls(_tls->get());
    }
    {
        _clients[new_fd] = newClient;
    }
    Epoll::GetInstance()->Join(new_fd, newClient);
    LOG_INFO("New client accepted and added to epoll");
}

std::expected<void, std::string> TcpServer::sendToAllClients(const char *msg, size_t size)
{

    std::vector<std::shared_ptr<Client>> local_clients;
    // std::lock_guard<std::mutex> lock(_clientsMtx);

    {

        for (const auto &[fd, client] : _clients)
        {
            local_clients.push_back(client);
        }
    }

    if (local_clients.empty())
    {
        return std::unexpected("No clients connected");
    }

    bool atLeastOneSuccess = false;
    int failedCount = 0;
    for (const auto &client : local_clients)
    {
        auto sendingResult = sendToClient(*client, msg, size);

        if (sendingResult.has_value())
        {
            atLeastOneSuccess = true;
        }
        else
        {
            failedCount++;
            // std::cout << "[ERROR] sendingResult: " << sendingResult.error() << "\n";
            LOG_ERROR("Failed to send to client %s: %s",
                      client->getIp().c_str(),
                      sendingResult.error().c_str());
        }
    }

    if (!atLeastOneSuccess)
    {
        std::string finalError = "Failed to send to any client (" + std::to_string(failedCount) + " failures)";
        LOG_ERROR("%s", finalError.c_str());
        //  / return std::unexpected("Failed to send to any client");
        return std::unexpected(finalError);
    }

    return {};
}

std::optional<std::shared_ptr<Client>> TcpServer::findClientByIp(const std::string &clientIP)
{
    for (const auto &[fd, client] : _clients)
    {
        if (client->getIp() == clientIP)
        {
            return client;
        }
    }
    return std::nullopt;
}

std::expected<void, std::string> TcpServer::sendToClient(const std::string &clientIP, const char *msg, size_t size)
{
    std::shared_ptr<Client> client_to_send = nullptr;
    {
        const auto client = findClientByIp(clientIP);

        if (!client.has_value())
        {
            return std::unexpected("Client " + clientIP + " not found");
        }
        client_to_send = client.value();
    }
    return sendToClient(*client_to_send, msg, size);
}

std::expected<void, std::string> TcpServer::sendToClient(Client &client, const char *msg, size_t size)
{
    try
    {
        client.send(msg, size);
    }
    catch (const std::runtime_error &error)
    {
        return std::unexpected(error.what());
    }
    return {};
}