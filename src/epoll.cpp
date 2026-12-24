#include <cstdint>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <algorithm>
#include <errno.h>
#include <netinet/in.h>
#include <string.h>
#include <memory>
#include <sys/epoll.h>

#include <sys/socket.h>
#include <unistd.h>
#include <sys/eventfd.h>

#include "../include/epoll.h"
#include "../include/log.h"

std::shared_ptr<Epoll> Epoll::GetInstance()
{
    static std::shared_ptr<Epoll> single = std::make_shared<Epoll>();
    return single;
}

Epoll::Epoll(int maxEvents) : maxevents_(maxEvents), loop_flag_(false)
{
    epollfd_ = ::epoll_create1(0);
    if (epollfd_ == -1)
    {
        std::stringstream errinfo;
        errinfo << "epoll create1" << strerror(errno);
        LOG_ERROR("epoll_create1 failed: %s", std::strerror(errno));
        throw std::runtime_error(errinfo.str());
    }
    efd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);

    if (efd_ == -1)
    {
        std::stringstream errinfo;
        errinfo << "Failed to create evenfd" << strerror(errno);
        LOG_ERROR("eventfd failed: %s", std::strerror(errno));
        throw std::runtime_error(errinfo.str());
    }

    struct epoll_event ev = {};
    ev.events = EPOLLIN;
    ev.data.fd = efd_;

    if (epoll_ctl(epollfd_, EPOLL_CTL_ADD, efd_, &ev) == -1)
    {
        const int err = errno;
        LOG_ERROR("epoll_ctl ADD eventfd=%d failed: %s", efd_, std::strerror(err));
        throw std::runtime_error(std::string("epoll_ctl: ") + std::strerror(err));
    }
    // logging::Scope ctx(epollfd_);

    // printf("Debug:{}%d\n", epollfd_);
    LOG_DEBUG("epoll created epollfd=%d eventfd=%d", epollfd_, efd_);
}

Epoll::~Epoll()
{
    LOG_DEBUG("epoll destroyed epollfd=%d eventfd=%d", epollfd_, efd_);
    ::close(efd_);
    ::close(epollfd_);
    printf("~Epoll:{}%d\n", epollfd_);
}

struct epoll_event Epoll::buildEpollEvents(const std::shared_ptr<Pollable> &poller_ptr,
                                           bool want_out,
                                           bool want_in)
{
    struct epoll_event ev = {};

    auto acceptable_ptr = std::dynamic_pointer_cast<Acceptable>(poller_ptr);
    if (acceptable_ptr)
    {
        ev.events |= EPOLLIN;
    }

    auto closable_ptr = std::dynamic_pointer_cast<Closable>(poller_ptr);
    if (closable_ptr)
    {
        ev.events |= EPOLLRDHUP | EPOLLHUP;
    }
    auto readwritable_ptr = std::dynamic_pointer_cast<ReadWritable>(poller_ptr);
    if (readwritable_ptr)
    {
        if (want_in)
            ev.events |= EPOLLIN;
        if (want_out)
            ev.events |= EPOLLOUT;
    }

    return ev;
}

void Epoll::Join(int sock_fd, std::shared_ptr<Pollable> poller_ptr)
{

    std::lock_guard<std::recursive_mutex> lock(mutex_);

    fd_pollers_.insert({sock_fd, poller_ptr});
    struct epoll_event ev = buildEpollEvents(poller_ptr);
    ev.data.fd = sock_fd;

    if (::epoll_ctl(epollfd_, EPOLL_CTL_ADD, sock_fd, &ev) == -1)
    {
        std::ostringstream errinfo;
        errinfo << "epoll_ctl: EPOLL_CTL_ADD(Join):" << strerror(errno);
        throw std::runtime_error(errinfo.str());
    }

    printf("[DBG] Epoll Join:%d with events:0x%X\n ", sock_fd, static_cast<unsigned int>(ev.events));
}

void Epoll::Leave(int sock_fd)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);

    if (fd_pollers_.find(sock_fd) == fd_pollers_.end())
    {
        return;
    }
    if (::epoll_ctl(epollfd_, EPOLL_CTL_DEL, sock_fd, nullptr) == -1)
    {
        std::ostringstream errinfo;
        errinfo << "epoll_ctl: EPOLL_CTL_DEL(Leave):" << strerror(errno);
        throw std::runtime_error(errinfo.str());
    }
    fd_pollers_.erase(sock_fd);
    printf("Epoll leave:{}%d\n", sock_fd);
}

void Epoll::DataOutReady(int sock_fd)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto it = fd_pollers_.find(sock_fd);
    if (it == fd_pollers_.end())
    {
        return;
    }
    struct epoll_event ev = buildEpollEvents(it->second, /*want_out=*/true, /*want_in=*/true);

    ev.data.fd = sock_fd;
    ::epoll_ctl(epollfd_, EPOLL_CTL_MOD, sock_fd, &ev);
}

void Epoll::Wait()
{
    std::vector<struct epoll_event> events(maxevents_);

    // assert(!fd_pollers_.empty());

    loop_flag_ = true;
    while (loop_flag_.load(std::memory_order_acquire))
    {
        int nfds = ::epoll_wait(epollfd_, events.data(), maxevents_, -1);

        if (nfds < 0)
        {
            if (errno == EINTR)
                continue;
            std::ostringstream errinfo;
            errinfo << "epoll_wait:" << strerror(errno);
            throw std::runtime_error(errinfo.str());
        }

        for (int i = 0; i < nfds; ++i)
        {
            int fd = events[i].data.fd;

            if (fd == efd_)
            {
                onEventFd();
                continue;
            }

            std::lock_guard<std::recursive_mutex> lock(mutex_);
            auto it = fd_pollers_.find(fd);

            if (it == fd_pollers_.end())
                continue;

            auto poller_ptr = it->second;

            auto acceptable_ptr = std::dynamic_pointer_cast<Acceptable>(poller_ptr);
            if (acceptable_ptr)
            {
                onSocketAccept(fd);
            }
            else
            {
                if (events[i].events & EPOLLHUP)
                {
                    ssize_t result = ::recv(fd, nullptr, 0, MSG_DONTWAIT);
                    if (result < 0)
                    {
                        if ((errno != ENOTCONN) && (errno != EAGAIN) && (errno != EWOULDBLOCK))
                        {
                            onSocketClose(fd);
                            continue;
                        }
                    }
                }
                if (events[i].events & EPOLLRDHUP)
                {
                    onSocketClose(fd);
                    continue;
                }

                if (events[i].events & EPOLLIN)
                {
                    onSocketRead(fd);
                }

                if (events[i].events & EPOLLOUT)
                {
                    onSocketWrite(fd);
                }
            }
        }
    }
}
void Epoll::onEventFd()
{
    uint64_t val = 0;
    [[maybe_unused]] ssize_t n = ::read(efd_, &val, sizeof(val));
}

void Epoll::DataOutClear(int sock_fd)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    auto poller_ptr = fd_pollers_.at(sock_fd);
    struct epoll_event ev = buildEpollEvents(poller_ptr, /*want_out=*/false, /*want_in=*/true);
    ev.data.fd = sock_fd;
    if (::epoll_ctl(epollfd_, EPOLL_CTL_MOD, sock_fd, &ev) == -1)
    {
        std::ostringstream errinfo;
        errinfo << "epoll_ctl: EPOLL_CTL_MOD(DataOutClear):" << strerror(errno);
        throw std::runtime_error(errinfo.str());
    }
    printf("Epoll DataOutClear:%d with events:0x%X\n", sock_fd, static_cast<unsigned int>(ev.events));
}

void Epoll::Terminate()
{
    loop_flag_.store(false, std::memory_order_release);
    uint64_t value = 1;
    [[maybe_unused]] ssize_t n = ::write(efd_, &value, sizeof(value));
}

void Epoll::onSocketAccept(int listen_sock)
{
    auto poller_ptr = fd_pollers_.at(listen_sock);
    auto acceptable_ptr = std::dynamic_pointer_cast<Acceptable>(poller_ptr);

    if (acceptable_ptr)
    {
        acceptable_ptr->OnAccept(listen_sock);
    }
}

void Epoll::onSocketClose(int sock_fd)
{
    if (::epoll_ctl(epollfd_, EPOLL_CTL_DEL, sock_fd, nullptr) == -1)
    {
        std::ostringstream errinfo;
        errinfo << "epoll_ctl: EPOLL_CTL_DEL(onSocketClose):" << strerror(errno);
        throw std::runtime_error(errinfo.str());
    }
    auto poller_ptr = fd_pollers_.at(sock_fd);
    fd_pollers_.erase(sock_fd);

    printf("Epoll onSocketClose:{} %d \n", sock_fd);

    auto closable_ptr = std::dynamic_pointer_cast<Closable>(poller_ptr);
    if (closable_ptr)
    {
        closable_ptr->OnClose(sock_fd);
    }

    if (fd_pollers_.empty())
    {
        loop_flag_.store(false, std::memory_order_release);
    }
}

void Epoll::onSocketRead(int sock_fd)
{
    auto poller_ptr = fd_pollers_.at(sock_fd);
    auto readwritable_ptr = std::dynamic_pointer_cast<ReadWritable>(poller_ptr);
    if (readwritable_ptr)
    {

        readwritable_ptr->OnRead(sock_fd);
    }
}

void Epoll::onSocketWrite(int sock_fd)
{

    auto poller_ptr = fd_pollers_.at(sock_fd);
    auto readwritable_ptr = std::dynamic_pointer_cast<ReadWritable>(poller_ptr);
    if (readwritable_ptr)
    {

        readwritable_ptr->OnWrite(sock_fd);
    }
}