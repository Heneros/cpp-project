#pragma once

#include <string>
#include <functional>
#include <atomic>
#include <memory>
#include <vector>
#include <openssl/ssl.h>

#include "tls.h"
#include "client_observer.h"
#include "client_event.h"
#include "file_descriptor.h"
#include "pollable.h"
#include "epoll.h"

class Client : public ReadWritable
{
    using client_event_handler_t = std::function<void(const Client &, ClientEvent, const std::string &)>;

public:
    Client(int fd);
    ~Client() override;

    bool operator==(const Client &other) const;

    void setIp(const std::string &ip) { _ip = ip; };
    std::string getIp() const { return _ip; }

    void setEventHandler(const client_event_handler_t &eventHandler) { _eventHandlerCallback = eventHandler; };

    bool isConnected() const { return _isConnected; }

    int Sock() const { return _sockfd.get(); }

    void send(const char *msg, size_t msgSize);
    void close();

    void print() const;
    void Disconnect(int sock_fd, const std::string &reason);
    void OnRead(int sock_fd) override;
    void OnWrite(int sock_fd) override;
    void OnClose(int sock_fd) override;
    void EnableTls(SSL_CTX *ctx);

private:
    FileDescriptor _sockfd;
    std::string _ip = "";
    std::atomic<bool> _isConnected{true};

    std::vector<char> _write_buffer;

    client_event_handler_t _eventHandlerCallback;

    void publishEvent(ClientEvent clientEvent, const std::string &msg = "");
    std::unique_ptr<tls::Context> _tls;

    SSL *_ssl = nullptr;
    bool _tlsReady = false;
    void DriveHandshake(int fd);

protected:
};