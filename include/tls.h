#pragma once
#include <openssl/ssl.h>
#include <openssl/err.h>

#include <stdexcept>
#include <string>

namespace tls
{
    inline std::string Err()
    {
        char b[256];
        ERR_error_string_n(ERR_get_error(), b, sizeof b);
        return b;
    }

    class Context
    {
    public:
        Context(const char *cert, const char *key)
        {
            ctx_ = SSL_CTX_new(TLS_server_method());
            if (!ctx_)
            {
                throw std::runtime_error("SSL_CTX_new" + Err());
            }
            SSL_CTX_set_min_proto_version(ctx_, TLS1_2_VERSION);
            SSL_CTX_set_mode(ctx_, SSL_MODE_ENABLE_PARTIAL_WRITE | SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
            if (SSL_CTX_use_certificate_file(ctx_, cert, SSL_FILETYPE_PEM) <= 0)
            {
                throw std::runtime_error("cert: " + Err());
            }
            if (SSL_CTX_use_PrivateKey_file(ctx_, key, SSL_FILETYPE_PEM) <= 0)
            {
                throw std::runtime_error("key: " + Err());
            }

            if (!SSL_CTX_check_private_key(ctx_))
            {
                throw std::runtime_error("key/cert mismatch");
            }
        }

        ~Context()
        {
            SSL_CTX_free(ctx_);
        }
        Context(const Context &) = delete;
        SSL_CTX *get() const { return ctx_; }

    private:
        SSL_CTX *ctx_ = nullptr;
    };

};