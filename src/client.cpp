#include <cstdio>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <stdexcept>
#include <sys/socket.h>
#include <iostream>

// #include <thread>
#include "../include/epoll.h"
#include "../include/client.h"
#include "../include/common.h"
#include "../include/client.h"

Client::Client(int fileDescriptor)
{
    _sockfd.set(fileDescriptor);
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

// void Client::startListen()
// {
//     setConnected(true);
//     _receiveThread = new std::jthread(&Client::receiveTask, this);
// }

void Client::send(const char *msg, size_t msgSize)
{

    ssize_t numBytesSent = ::send(_sockfd.get(), msg, msgSize, MSG_NOSIGNAL);

    ;
    if (numBytesSent < 0)
    {
        throw std::runtime_error(strerror(errno));
    }

    if (static_cast<size_t>(numBytesSent) < msgSize)
    {
        char errorMsg[100];
        snprintf(errorMsg, sizeof(errorMsg), "Only %ld bytes out of %zu were sent", numBytesSent, msgSize);
        throw std::runtime_error(errorMsg);
    }
}

void Client::OnWrite(int sock_fd)
{
}

void Client::OnRead(int sock_fd)
{
    char receivedMessage[MAX_PACKET_SIZE] = {0};

    ssize_t numOfBytesReceived = recv(sock_fd, receivedMessage, sizeof(receivedMessage) - 1, 0);
    if (numOfBytesReceived < 1)
    {
        std::string disconnectionMessage = (numOfBytesReceived == 0) ? "Client closed connection" : strerror(errno);
        _isConnected = false;
        publishEvent(ClientEvent::DISCONNECTED, disconnectionMessage);

        Epoll::GetInstance()->Leave(sock_fd);
        ::close(sock_fd);
        return;
    }
    else
    {
        publishEvent(ClientEvent::INCOMING_MSG, std::string(receivedMessage, numOfBytesReceived));
    }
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
}
void Client::OnClose(int sock_fd)
{
    _isConnected = false;
    publishEvent(ClientEvent::DISCONNECTED, "Connection closed by Epoll");
    ::close(sock_fd);
}

void Client::close()
{
    if (_isConnected)
    {
        _isConnected = false;
        ::close(_sockfd.get());
    }
}