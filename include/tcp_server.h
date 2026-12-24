#pragma once

#include <vector>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <unordered_map>
#include <cstdint>

#include <thread>
#include <functional>
#include <cstring>
#include <errno.h>
#include <iostream>
#include <mutex>
#include <optional>
#include <expected>

#include <memory>
#include <sys/select.h>
#include <fcntl.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include "server_observer.h"
#include "client.h"
#include "file_descriptor.h"
#include "pipe_ret_t.h"
#include "pollable.h"
#include "tls.h"
#include "epoll.h"

class TcpServer : public Acceptable, public std::enable_shared_from_this<TcpServer>
{
private:
    FileDescriptor _sockfd;
    struct sockaddr_storage _serverAddress;
    socklen_t _serverAddressLength;

    std::unordered_map<int, std::shared_ptr<Client>> _clients;
    std::vector<server_observer_t> _subscribers;

    struct sockaddr_storage _clientAddress;
    socklen_t _clientAddressLength;

    fd_set _fds;

    std::unique_ptr<std::jthread> _clientsRemoverThread;

    std::atomic<bool> _stopRemoveClientsTask;

    void publishClientMsg(const Client &client, const char *msg, size_t msgSize);
    void publishClientDisconnected(const std::string &, const std::string &);

    std::expected<void, std::string> waitForClient(uint32_t timeout);
    void clientEventHandler(const Client &, ClientEvent, const std::string &msg);

    void removeDeadClients();
    void terminateDeadClientsRemover();

    std::expected<void, std::string> sendToClient(Client &client, const char *msg, size_t size);
    std::optional<std::shared_ptr<Client>> findClientByIp(const std::string &clientIP);
    std::unique_ptr<tls::Context> _tls;

public:
    TcpServer();
    ~TcpServer();

    std::expected<void, std::string> start(int port, int maxNumOfClients = 5);

    void initializeSocket();
    void bindAddress(int port);
    void listenToClients(int maxNumOfClients);
    // std::string acceptClient(std::uint32_t timeout);

    void subscribe(const server_observer_t &observer);

    std::expected<void, std::string> sendToAllClients(const char *msg, size_t size);
    std::expected<void, std::string> sendToClient(const std::string &clientIP, const char *msg, size_t size);

    std::expected<void, std::string> deleteClient(const std::string &clientIp);

    std::expected<void, std::string> close();
    void printClients();

protected:
    void OnAccept(int listen_sock) override;
};