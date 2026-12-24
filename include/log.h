#pragma once
#include <strings.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <mutex>

#include <netdb.h>
#include <sys/socket.h>
#include <sys/un.h>

#ifdef __linux__
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace logging
{
    inline FILE *&sink();
    inline std::mutex &sink_mutex();
    inline void close_file();
    inline bool open_file(const char *path);

    enum class Level : int
    {
        Trace = 0,
        Debug,
        Info,
        Warn,
        Error,
        Off
    };

#ifndef LOG_COMPILE_LEVEL
#define LOG_COMPILE_LEVEL 0
#endif

    inline Level &current_level()
    {
#ifdef NDEBUG
        static Level lvl = Level::Info;
#else
        static Level lvl = Level::Trace;
#endif
        return lvl;
    }

    inline void set_level(Level lvl) { current_level() = lvl; }

    inline FILE *&sink()
    {
        static FILE *f = stderr;
        return f;
    }
    inline bool open_file(const char *path)
    {
        FILE *f = std::fopen(path, "a");
        if (!f)
            return false;

        std::setvbuf(f, nullptr, _IOLBF, 0);
        {
            std::lock_guard<std::mutex> lk(sink_mutex());
            if (sink() != stderr && sink() != stdout)
            {
                std::fflush(sink());
                std::fclose(sink());
            }
            sink() = f;
        }

        static bool registered = false;

        if (!registered)
        {
            std::atexit([]
                        { close_file(); });
            registered = true;
        }
        return true;
    }
    inline void close_file()
    {
        std::lock_guard<std::mutex> lk(sink_mutex());
        if (sink() != stderr && sink() != stdout)
        {
            std::fflush(sink());
            std::fclose(sink());
        }
        sink() = stderr;
    }
    inline void init_from_env()
    {
        const char *s = std::getenv("LOG_LEVEL");
        if (s)
        {
            if (!strcasecmp(s, "trace"))
                set_level(Level::Trace);
            else if (!strcasecmp(s, "debug"))
                set_level(Level::Debug);
            else if (!strcasecmp(s, "info"))
                set_level(Level::Info);
            else if (!strcasecmp(s, "warn"))
                set_level(Level::Warn);
            else if (!strcasecmp(s, "error"))
                set_level(Level::Error);
        }

        const char *path = std::getenv("LOG_FILE");

        if (path && *path)
        {
            if (!open_file(path))
                std::fprintf(sink(), "cannot open log file '%s': %s\n",
                             path, std::strerror(errno));
        }
    }

    inline const char *to_string(Level lvl)
    {
        switch (lvl)
        {
        case Level::Trace:
            return "TRACE";
        case Level::Debug:
            return "DEBUG";
        case Level::Info:
            return "INFO";
        case Level::Warn:
            return "WARN";
        case Level::Error:
            return "ERROR";
        default:
            return "OFF";
        }
    }

    inline long tid()
    {
#ifdef __linux__
        return static_cast<long>(::syscall(SYS_gettid));
#else
        return 0;
#endif
    }

    struct Context
    {
        int fd = -1;
        char peer[64] = "-";
    };

    inline Context &tls_context()
    {
        static thread_local Context ctx;
        return ctx;
    }

    inline std::mutex &sink_mutex()
    {
        static std::mutex m;
        return m;
    }

    class Scope
    {
    public:
        Scope(int fd, const char *peer) : saved_(tls_context())
        {
            Context &c = tls_context();
            c.fd = fd;
            std::snprintf(c.peer, sizeof(c.peer), "%s", peer ? peer : "-");
        }
        ~Scope() { tls_context() = saved_; }

        Scope(const Scope &) = delete;
        Scope &operator=(const Scope &) = delete;

    private:
        Context saved_;
    };

    inline void FormatPeer(const sockaddr_storage &ss, socklen_t len,
                           char *out, size_t n)
    {
        if (ss.ss_family == AF_UNIX)
        {
            std::snprintf(out, n, "unix");
            return;
        }

        char host[NI_MAXHOST] = {};
        char serv[NI_MAXSERV] = {};

        if (::getnameinfo(reinterpret_cast<const sockaddr *>(&ss), len, host, sizeof(host), serv, sizeof(serv), NI_NUMERICHOST | NI_NUMERICSERV) != 0)
        {
            std::snprintf(out, n, "unknown");
            return;
        }
        if (ss.ss_family == AF_INET6)
            std::snprintf(out, n, "[%s]:%s", host, serv);
        else
            std::snprintf(out, n, "%s:%s", host, serv);
    }

    __attribute__((format(printf, 6, 7))) inline void emit(Level lvl, const char *file, int line,
                                                           int fd, const char *peer, const char *fmt, ...)
    {
        char msg[1024];

        va_list ap;
        va_start(ap, fmt);
        std::vsnprintf(msg, sizeof(msg), fmt, ap);
        va_end(ap);

        std::timespec ts{};
        std::timespec_get(&ts, TIME_UTC);
        std::tm tm{};
        ::localtime_r(&ts.tv_sec, &tm);

        char stamp[16];
        std::strftime(stamp, sizeof(stamp), "%H:%M:%S", &tm);
        std::lock_guard<std::mutex> lk(sink_mutex());

        std::fprintf(sink(), "%s.%03ld [%-5s] [t%ld] [fd=%d peer=%s] %s:%d: %s\n",
                     stamp, ts.tv_nsec / 1000000,
                     to_string(lvl), tid(), fd, peer, file, line, msg);
        if (lvl >= Level::Warn)
            std::fflush(sink());
    }
}

#define LOG_AT(lvl, ...)                                                           \
    do                                                                             \
    {                                                                              \
        if (static_cast<int>(lvl) >= LOG_COMPILE_LEVEL &&                          \
            static_cast<int>(lvl) >= static_cast<int>(::logging::current_level())) \
        {                                                                          \
            const auto &_ctx = ::logging::tls_context();                           \
            ::logging::emit(lvl, __FILE__, __LINE__, _ctx.fd, _ctx.peer,           \
                            __VA_ARGS__);                                          \
        }                                                                          \
    } while (0)

#define LOG_TRACE(...) LOG_AT(::logging::Level::Trace, __VA_ARGS__)
#define LOG_DEBUG(...) LOG_AT(::logging::Level::Debug, __VA_ARGS__)
#define LOG_INFO(...) LOG_AT(::logging::Level::Info, __VA_ARGS__)
#define LOG_WARN(...) LOG_AT(::logging::Level::Warn, __VA_ARGS__)
#define LOG_ERROR(...) LOG_AT(::logging::Level::Error, __VA_ARGS__)