#include <gtest/gtest.h>

#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "../include/client.h"

struct SocketPair
{
    int a{-1};
    int b{-1};

    SocketPair()
    {
        int sv[2];
        if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) != 0)
        {
            throw std::runtime_error("socketpair failed");
        }
        a = sv[0];
        b = sv[1];
    }
    ~SocketPair()
    {
        if (a >= 0)
            ::close(a);
        if (b >= 0)
            ::close(b);
    }
    SocketPair(const SocketPair &) = delete;
    SocketPair &operator=(const SocketPair &) = delete;
};

static int DupFd(int fd)
{
    int r = ::dup(fd);
    if (r < 0)
        throw std::runtime_error("dup failed");
    return r;
}

struct CapturedEvent
{
    ClientEvent event;
    std::string msg;
};

class ClientIntegration : public ::testing::Test
{
protected:
    SocketPair sp;
    int client_fd = -1;
    std::unique_ptr<Client> client;
    std::vector<CapturedEvent> events;

    void SetUp() override
    {
        client_fd = DupFd(sp.a);
        client = std::make_unique<Client>(client_fd);

        client->setEventHandler(
            [this](const Client &, ClientEvent e, const std::string &m)
            {
                events.push_back({e, m});
            });
    }

    void TearDown() override
    {
        client.reset();
    }
};

TEST_F(ClientIntegration, SendDeliversBytesToPeer)
{
    const char msg[] = "ping";

    ASSERT_NO_THROW(client->send(msg, 4));

    char buf[16] = {};

    ssize_t n = ::recv(sp.b, buf, sizeof(buf), 0);
    ASSERT_EQ(n, 4);
    EXPECT_EQ(std::string(buf, 4), "ping");
}

TEST_F(ClientIntegration, SendAfterPeerClosedThrows)
{
    ::close(sp.b);
    sp.b = -1;

    EXPECT_THROW(client->send("x", 1), std::runtime_error);
}

TEST_F(ClientIntegration, OnReadPublishesIncomingMessage)
{
    ASSERT_EQ(::write(sp.b, "hello", 5), 5);

    client->OnRead(client_fd);

    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].event, ClientEvent::INCOMING_MSG);
    EXPECT_EQ(events[0].msg, "hello");
}

TEST_F(ClientIntegration, OnReadEofPublishesDisconnect)
{
    ::shutdown(sp.b, SHUT_WR);
    client->OnRead(client_fd);

    ASSERT_FALSE(events.empty());
    EXPECT_EQ(events.back().event, ClientEvent::DISCONNECTED);
    EXPECT_FALSE(client->isConnected());
}

TEST_F(ClientIntegration, OnReadWouldBlockShouldNotDisconnect)
{
    int flags = ::fcntl(client_fd, F_GETFL);
    ASSERT_NE(flags, -1);
    ASSERT_NE(::fcntl(client_fd, F_SETFL, flags | O_NONBLOCK), -1);

    client->OnRead(client_fd);

    EXPECT_TRUE(events.empty());
    EXPECT_TRUE(client->isConnected());
}

TEST_F(ClientIntegration, OnClosePublishesDisconnect)
{
    client->OnClose(client_fd);

    ASSERT_FALSE(events.empty());
    EXPECT_EQ(events.back().event, ClientEvent::DISCONNECTED);
    EXPECT_FALSE(client->isConnected());
}

TEST_F(ClientIntegration, CloseMarksDisconnected)
{
    client->close();
    EXPECT_FALSE(client->isConnected());
}

TEST_F(ClientIntegration, TlsHandshakeSucceeds)
{
    tls::Context ctx("fd.crt", "fdd.key");

    auto client = std::make_shared<Client>(sp.a);

    client->EnableTls(ctx.get());
    EXPECT_TRUE(client->isConnected());
}