#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "common.h"

struct BanEntry
{
    std::string ip;
    std::string reason;
    std::optional<std::int64_t> remaining_seconds;
};

class BanList
{

public:
    struct Policy
    {
        int threshold = 5;
        std::chrono::seconds window{600};
        std::chrono::seconds duration{3600};
    };
    BanList() = default;
    explicit BanList(Policy policy) : policy_(policy) {}

private:
    struct Ban
    {
        std::string reason;
        std::optional<Clock::time_point> expires;
    };
    struct Strikes
    {
        int count = 0;
        Clock::time_point first;
    };

    Policy policy_{};
};
