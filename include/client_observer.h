#pragma once
#include <memory>
#include <string>
#include <functional>

// #include "pipe_ret_t.h"

struct client_observer_t
{
    std::string wantedIP = "";
    std::function<void(std::shared_ptr<std::vector<char>> msg)> incomingPacketHandler;
    std::function<void(const std::string &reason)> disconnectionHandler = nullptr;
};