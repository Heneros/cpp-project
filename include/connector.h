#pragma once

#include <string>

#include <sys/socket.h>

#include "stream.h"

class Connector : public Stream
{
public:
    Connector(Stream::Type type, int domain);
    Connector() : Connector(Stream::Type::Unframed, AF_INET) {}
    Connector(int domain) : Connector(Stream::Type::Unframed, domain) {}
    ~Connector();

    Connector(const Connector &) = delete;
    Connector(Connector &&) = delete;

    int Sock() { return sock_fd_; };
    void Bind(const std::string &ipaddr, int port);

    void Bind(const std::string &unix_path);
    void Connect(const std::string &ipaddr, int port);

    void Connect(const std::string &unix_path);

    void Enqueue(std::vector<Byte> data);

protected:
    void OnWrite(int sock_fd) override;

private:
    void SetReadReady();
    void ClearReadReady();
    void SetWriteReady();
    void ClearWriteReady();

    int domain_;
    int sock_fd_;
    bool connected_;
};
