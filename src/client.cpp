#include <cstdio>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <stdexcept>
#include <sys/socket.h>
#include <iostream>

// #include <thread>
#include "epoll.h"
#include "client.h"
#include "common.h"
#include "client.h"
#include "log.h"

Client::Client(int fileDescriptor) : _ssl(nullptr), _tlsReady(false)
{

    _sockfd.set(fileDescriptor);

    const char *peer_str = _ip.empty() ? "unknown" : _ip.c_str();

    logging::Scope ctx(_sockfd.get(), peer_str);

    LOG_INFO("Client created, fd=%d", _sockfd.get());
}

Client::~Client()
{
    if (_isConnected)
    {
        close();
    }
}

bool Client::operator==(const Client &other) const
{
    if ((this->_sockfd.get() == other._sockfd.get()) &&
        (this->_ip == other._ip))
    {
        return true;
    }
    return false;
}

void Client::send(const char *msg, size_t msgSize)
{
    logging::Scope ctx(_sockfd.get(), _ip.empty() ? "unknown" : _ip.c_str());
    size_t numBytesSent = _ssl ? SSL_write(_ssl, msg, static_cast<int>(msgSize)) : ::send(_sockfd.get(), msg, msgSize, MSG_NOSIGNAL);
    if (numBytesSent < 0)
    {
        if (_ssl)
        {
            int e = SSL_get_error(_ssl, numBytesSent);
            if (e == SSL_ERROR_WANT_WRITE || e == SSL_ERROR_WANT_READ)
            {

                errno = EAGAIN;
                return;
            }
        }
        throw std::runtime_error(std::string("send failed: ") + strerror(errno));
    }
    if (static_cast<size_t>(numBytesSent) < msgSize)
    {
        char errorMsg[128];
        snprintf(errorMsg, sizeof(errorMsg), "Only %zd bytes out of %zu were sent", numBytesSent, msgSize);
        throw std::runtime_error(errorMsg);
    }
}

void Client::OnWrite(int sock_fd)
{
    logging::Scope ctx(sock_fd, _ip.empty() ? "unknown" : _ip.c_str());
    if (_ssl && !_tlsReady)
    {
        DriveHandshake(sock_fd);
        return;
    }
}

void Client::OnRead(int sock_fd)
{
    logging::Scope ctx(sock_fd, _ip.c_str());
    if (_ssl && !_tlsReady)
    {
        DriveHandshake(sock_fd);
        if (!_tlsReady)
        {

            return;
        }
    }
    ssize_t numOfBytesReceived = 0;
    char receivedMessage[MAX_PACKET_SIZE] = {0};

    if (_ssl)
    {
        int r = SSL_read(_ssl, receivedMessage, sizeof(receivedMessage) - 1);
        if (r > 0)
        {
            numOfBytesReceived = r;
        }
        else
        {
            int err = SSL_get_error(_ssl, r);
            if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE)
            {
                return;
            }
            if (err == SSL_ERROR_ZERO_RETURN)
            {
                Disconnect(sock_fd, "TLS clean shutdown");
                return;
            }
            Disconnect(sock_fd, std::string("SSL_read error: ") + tls::Err());
            return;
        }
    }
    else
    {
        numOfBytesReceived = ::recv(sock_fd, receivedMessage, sizeof(receivedMessage) - 1, 0);

        if (numOfBytesReceived == 0)
        {
            Disconnect(sock_fd, "Client closed connection (EOF)");
            return;
        }

        if (numOfBytesReceived < 0)
        {
            int err = errno;
            if (err == EAGAIN || err == EWOULDBLOCK || err == EINTR)
            {
                return;
            }
            Disconnect(sock_fd, std::string("recv error: ") + strerror(err));
            return;
        }
    }
    publishEvent(ClientEvent::INCOMING_MSG, std::string(receivedMessage, static_cast<size_t>(numOfBytesReceived)));
}

void Client::publishEvent(ClientEvent clientEvent, const std::string &msg)
{
    if (_eventHandlerCallback)
    {
        _eventHandlerCallback(*this, clientEvent, msg);
    }
}

void Client::print() const
{
    const std::string connected = isConnected() ? "True" : "False";

    std::cout << "-----------------\n"
              << "IP address: " << getIp() << std::endl
              << "Connected?: " << connected << std::endl
              << "Socket FD: " << _sockfd.get() << std::endl;

    LOG_INFO("Client info: IP=%s, Connected=%s, FD=%d",
             getIp().c_str(),
             connected.c_str(),
             _sockfd.get());
}
void Client::OnClose(int sock_fd)
{
    logging::Scope ctx(sock_fd, _ip.empty() ? "unknown" : _ip.c_str());
    _isConnected = false;
    publishEvent(ClientEvent::DISCONNECTED, "Connection closed by Epoll");
    ::close(sock_fd);
}

void Client::close()
{

    logging::Scope ctx(_sockfd.get(), _ip.empty() ? "unknown" : _ip.c_str());
    LOG_INFO("Client connection closed for fd=%d", _sockfd.get());
    if (_isConnected)
    {
        _isConnected = false;
        ::close(_sockfd.get());
    }
}

void Client::Disconnect(int sock_fd, const std::string &reason)
{
    logging::Scope ctx(sock_fd, _ip.empty() ? "unknown" : _ip.c_str());
    if (!_isConnected)
    {
        return;
    }
    _isConnected = false;

    if (_ssl)
    {
        int shutdown_result = SSL_shutdown(_ssl);
        if (shutdown_result == 0)
        {
            SSL_shutdown(_ssl);
        }
        SSL_free(_ssl);
        _ssl = nullptr;
        LOG_INFO("TLS session closed for fd=%d", sock_fd);
    }
    publishEvent(ClientEvent::DISCONNECTED, reason);
    Epoll::GetInstance()->Leave(sock_fd);
    ::close(sock_fd);
}

void Client::EnableTls(SSL_CTX *ctx)
{
    logging::Scope ctx_log(_sockfd.get(), _ip.empty() ? "unknown" : _ip.c_str());

    LOG_INFO("Enabling TLS for fd=%d", _sockfd.get());
    _ssl = SSL_new(ctx);
    if (!_ssl)
    {
        LOG_ERROR("SSL_new failed: %s", tls::Err().c_str());
        Disconnect(_sockfd.get(), "Failed to create SSL object");
        return;
    }
    SSL_set_fd(_ssl, _sockfd.get());
    SSL_set_accept_state(_ssl);
}

void Client::DriveHandshake(int fd)
{

    logging::Scope ctx_log(_sockfd.get(), _ip.empty() ? "unknown" : _ip.c_str());

    int r = SSL_accept(_ssl);
    if (r == 1)
    {
        _tlsReady = true;

        const SSL_CIPHER *cipher = SSL_get_current_cipher(_ssl);
        const char *cipher_name = cipher ? SSL_CIPHER_get_name(cipher) : "unknown";

        LOG_INFO("TLS handshake successful: %s", cipher_name);
        Epoll::GetInstance()->DataOutClear(fd);
        return;
    }

    int e = SSL_get_error(_ssl, r);
    if (e == SSL_ERROR_WANT_WRITE)
    {
        Epoll::GetInstance()->DataOutReady(fd);
        return;
    }
    else if (e != SSL_ERROR_WANT_READ)
    {
        return;
    }

    LOG_WARN("TLS handshake failed (fd=%d): %s. Closing connection.", fd, tls::Err().c_str());
    Disconnect(fd, "TLS handshake failed");
}