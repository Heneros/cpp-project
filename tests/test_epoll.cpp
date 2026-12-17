#include <gtest/gtest.h>

#include <sys/socket.h>
#include <unistd.h>

#include <chrono>
#include <functional>
#include <stdexcept>
#include <thread>

#include "../include/epoll.h"
#include "../include/pollable.h"

struct SocketPair
{
    int a{-1};
    int b{-1};

    SocketPair()
    {
        int sv[2];
        if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, sv) != 0)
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

class FakeClient : public ReadWritable, public Closable
{
public:
    void OnRead(int fd) override
    {
        ++read_calls;
        last_fd = fd;
        if (on_read)
            on_read();
    }
    void OnWrite(int) override { ++write_calls; }
    void OnClose(int) override { ++close_calls; }

    std::function<void()> on_read;
    int read_calls = 0;
    int write_calls = 0;
    int close_calls = 0;
    int last_fd = -1;
};

TEST(EpollTest, ConstructorDoesNotThrow)
{
    EXPECT_NO_THROW(Epoll e;);
}

TEST(EpollTest, JoinThenLeaveSucceeds)
{
    Epoll e;
    EXPECT_NO_THROW(e.Leave(9999));
}

TEST(EpollTest, JoinSameFdTwiceThrows)
{
    Epoll e;
    SocketPair sp;
    auto client = std::make_shared<FakeClient>();

    e.Join(sp.a, client);
    EXPECT_THROW(e.Join(sp.a, client), std::runtime_error);
    e.Leave(sp.a);
}

TEST(EpollTest, DataOutClearOnUnknownFdThrows)
{
    Epoll e;
    EXPECT_THROW(e.DataOutClear(9999), std::out_of_range);
}

TEST(EpollTest, TerminateBreaksWait)
{
    Epoll e;

    std::thread worker([&e]
                       { e.Wait(); });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    e.Terminate();

    worker.join();
    SUCCEED();
}

TEST(EpollTest, WaitDeliversOnReadWhenDataArrives)
{
    Epoll e;
    SocketPair sp;
    auto client = std::make_shared<FakeClient>();

    client->on_read = [&e]
    { e.Terminate(); };
    e.Join(sp.a, client);

    std::thread worker([&e]
                       { e.Wait(); });

    const char msg[] = "ping";
    ASSERT_EQ(::write(sp.b, msg, sizeof(msg)), static_cast<ssize_t>(sizeof(msg)));

    worker.join();

    EXPECT_EQ(client->read_calls, 1);
    EXPECT_EQ(client->last_fd, sp.a);
}
