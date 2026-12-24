
# Tcp server on C++

A modern, high-performance multithreaded TCP server written in C++ with epoll-based event handling, IPv4/IPv6 support, static file serving, and TLS encryption.




###  Planned for Future
- **С++26**  — С++ new features from 26 version to project
- **AES message decryption** — End-to-end encryption for message payloads
- **Google Test integration** — Unit and integration test suite
- **Client management API** — `deleteClient()` functionality for runtime client removal
- **IP-based client banning** — Security feature to block malicious clients
- **10,000+ concurrent connections** — Scalable architecture supporting massive client loads
- **Static file serving** — Serves files from directory with automatic MIME type detection
- **Directory traversal protection** — Security measures to prevent path traversal attacks
- **Browser-accessible static pages** — Serve HTML, CSS, JavaScript, images, and other static content
- **OpenSSL integration** — TLS/SSL support for secure encrypted connections
- **Python** - Implement debug and analyze logs, automatization 
- **cross-platform** support add
- **Docs** 


## Implemented

- **Docker** - Launch through 
- **Auto-detection of IPv4/IPv6** — Automatically determines and handles both address families
- **IPv6 support with sockaddr_storage** — Unified address handling for seamless IPv4/IPv6 compatibility
- **Epoll + Thread Pool** — Efficient event-driven I/O with worker thread pool for optimal performance
- **Message logging system** — Comprehensive logging for monitoring and debugging
---

##  Build and Launch

### Prerequisites
- Linux (required for `epoll`)
- C++20 compatible compiler (GCC 11+ or Clang 14+)
- CMake
- OpenSSL

**Build project** `./build.sh`

**Start Server** `LOG_FILE=server.log ./build/tcp_server`

**Start Client** `./build/tcp_client`

**Start Tests** `ctest --test-dir build --output-on-failure`