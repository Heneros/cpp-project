#include <gtest/gtest.h>
#include <sys/socket.h>
#include <unistd.h>
#include <csignal>

#include <stdexcept>
#include "stream.h"

namespace
{
    struct SocketPair
    {
        int a{-1}, b{-1};
        SocketPair()
        {
            int sv[2];
            if (::socketpair(AF_UNIX, SOCK_STREAM, 0, sv) != 0)
            {
                throw std::runtime_error(std::string("socketpair: ") + std::strerror(errno));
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

    class TestStream : public Stream
    {

    public:
        explicit TestStream(Stream::Type t) : Stream(t) {}
        using Stream::OnRead;
        using Stream::OnWrite;
        using Stream::SetBytesNeeded;

        std::vector<Byte> last_received;
        std::vector<std::vector<Byte>> frames;

    protected:
        void OnRecv(std::vector<Byte> data) override
        {
            last_received.insert(last_received.end(), data.begin(), data.end());
            frames.push_back(std::move(data));
        }
    };

    std::vector<Byte> ToBytes(const std::string &s)
    {
        return std::vector<Byte>(s.begin(), s.end());
    }
    std::string ToString(const std::vector<Byte> &v)
    {
        if (v.empty())
            return {};
        return std::string(reinterpret_cast<const char *>(v.data()), v.size());
    }

    void SendAll(int fd, const std::string &s)
    {
        size_t off = 0;
        while (off < s.size())
        {

            ssize_t n = ::send(fd, s.data() + off, s.size() - off, MSG_NOSIGNAL);
            if (n <= 0)
                throw std::runtime_error("SendAll failed");
            off += static_cast<size_t>(n);
        }
    }
    std::string RecvExact(int fd, size_t n)
    {

        std::string out(n, '\0');
        size_t off = 0;
        while (off < n)
        {
            ssize_t k = ::recv(fd, &out[off], n - off, 0);
            if (k <= 0)
                throw std::runtime_error("RecvExact failed");
            off += static_cast<size_t>(k);
        }
        return out;
    }
}

class StreamTest : public ::testing::Test
{
protected:
    static void SetUpTestSuite() { ::signal(SIGPIPE, SIG_IGN); }

    SocketPair sp;
};

TEST(StreamQueue, EnqueueIncrementsPacketCount)
{
    TestStream s(Stream::Type::Unframed);
    EXPECT_EQ(0, s.PktsEnqueued());
    s.Enqueue(ToBytes("a"));
    s.Enqueue(ToBytes("b"));
    EXPECT_EQ(2, s.PktsEnqueued());
}

TEST_F(StreamTest, WriteDeliversEnqueuedDataToPeer)
{
    TestStream s(Stream::Type::Unframed);
    s.Enqueue(ToBytes("ping"));

    s.OnWrite(sp.b);

    EXPECT_EQ(0, s.PktsEnqueued());
    EXPECT_EQ("ping", RecvExact(sp.a, 4));
}

TEST_F(StreamTest, WriteDeliversTwoMessagesInOrder)
{
    TestStream s(Stream::Type::Unframed);
    s.Enqueue(ToBytes("AAA"));
    s.Enqueue(ToBytes("BBB"));

    s.OnWrite(sp.b);

    EXPECT_EQ(0, s.PktsEnqueued());
    EXPECT_EQ("AAABBB", RecvExact(sp.a, 6));
}

TEST_F(StreamTest, WriteAfterPeerClosedThrows)
{
    TestStream s(Stream::Type::Unframed);
    ::close(sp.a);
    sp.a = -1;

    s.Enqueue(ToBytes("x"));
    EXPECT_THROW(s.OnWrite(sp.b), std::runtime_error);
}

TEST(StreamFramed, ReceivesExactFrame)
{

    int fds[2];
    ASSERT_EQ(0, socketpair(AF_UNIX, SOCK_STREAM, 0, fds));

    TestStream stream(Stream::Type::Framed);
    stream.SetBytesNeeded(4);

    const char payload[] = "ABCD";
    ASSERT_EQ(4, send(fds[0], payload, 4, 0));

    stream.OnRead(fds[1]);

    EXPECT_EQ(4, stream.last_received.size());
    EXPECT_EQ('A', stream.last_received[0]);

    close(fds[0]);
    close(fds[1]);
}

TEST_F(StreamTest, UnframedDeliversWhateverArrives)
{
    TestStream s(Stream::Type::Unframed);
    s.SetBytesNeeded(64);

    SendAll(sp.a, "hello");
    s.OnRead(sp.b);

    ASSERT_EQ(1u, s.frames.size());
    EXPECT_EQ("hello", ToString(s.frames[0]));
}

// TEST_F(StreamTest, UnframedWithoutBufferReceivesNothing)
// {
//     TestStream s(Stream::Type::Unframed);

//     SendAll(sp.a, "hello");
//     s.OnRead(sp.b);

//     EXPECT_TRUE(s.frames.empty());
// }