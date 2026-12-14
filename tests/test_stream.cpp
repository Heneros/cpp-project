#include <gtest/gtest.h>
#include <sys/socket.h>
#include <unistd.h>

#include "stream.h"

class TestStream : public Stream
{

public:
    explicit TestStream(Stream::Type t) : Stream(t) {}
    using Stream::OnRead;
    using Stream::OnWrite;
    using Stream::SetBytesNeeded;

    std::vector<Byte> last_received;

protected:
    void OnRecv(std::vector<Byte> data) override
    {
        last_received.insert(last_received.end(), data.begin(), data.end());
    }
};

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