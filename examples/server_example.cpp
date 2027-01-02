
#ifdef SERVER_EXAMPLE

#include <iostream>
#include <memory>
#include <limits>
#include <atomic>
#include <string>
#include <thread>

#include "epoll.h"
#include "tcp_server.h"
#include "log.h"
#include "http.h"
#include "routes.h"

using namespace std;

std::shared_ptr<TcpServer> server;

server_observer_t observer1, observer2;
std::atomic<bool> keepRunning{true};

void printMenu()
{
    std::cout << "\n\nselect one of the following options: \n"
              << "1. send all clients a message\n"
              << "2. print list of accepted clients\n"
              << "3. send message to a specific client\n"
              << "4. close server and exit\n";
    std::cout.flush();
}

void onIncomingMsg1(const std::string &clientIP, const char *msg, size_t size)
{
    std::string msgStr(msg, size);
    std::cout << "\n--- Observer1 got client msg ---\n"
              << msgStr << "\n------------------------------\n";

    HttpRequest request = parseRequest(msgStr);
    HttpResponse response = buildResponse(request, "./", false);
    std::string httpResponse = serializeResponse(response);

    auto result = server->sendToClient(clientIP, httpResponse.c_str(), httpResponse.size());
    if (!result.has_value())
    {
        std::cout << "Failed to send response: " << result.error() << "\n";
    }
    else
    {
        std::cout << "Response sent successfully!\n";
    }
    printMenu();
}

void onIncomingMsg2(const std::string &clientIP, const char *msg, size_t size)
{
    std::string msgStr(msg, size);
    std::cout << "Observer2 got client msg: " << msgStr << "\n";
}

void onClientDisconnected(const std::string &ip, const std::string &msg)
{
    std::cout << "Client: " << ip << " disconnected. Reason: " << msg << "\n";
    printMenu();
}

int getMenuSelection()
{
    std::string line;
    if (!std::getline(std::cin, line))
    {
        return 4;
    }
    line.erase(0, line.find_first_not_of(" \t\r\n")); 
    line.erase(line.find_last_not_of(" \t\r\n") + 1);

    if (line.empty())
    {
        return -1; 
    }

        try
    {
        return std::stoi(line);
    }
    catch (const std::exception &)
    {
        std::cout << "Invalid input. Please enter a number (1-4).\n";
        return -1;
    }
}

bool handleMenuSelection(int selection)

{
    static const int minSelection = 1;
    static const int maxSelection = 4;
    if (selection < minSelection || selection > maxSelection)
    {
        std::cout << "invalid selection: " << selection << ". selection must be b/w " << minSelection << " and " << maxSelection << "\n";
        return false;
    }
    switch (selection)
    {
    case 1:
    {
        std::string msg;
        std::cout << "type message to send to all connected clients:\n";
        getline(std::cin, msg);
        if (msg.empty())
        {
            std::cout << "Field empty";
            break;
        }
        cout << msg;

        auto sendingResult = server->sendToAllClients(msg.c_str(), msg.size());
        if (sendingResult.has_value())
        {
            std::cout << "sent message to all clients successfully\n";
        }
        else
        {
            std::cout << "failed to sent message: " << sendingResult.error() << "\n";
        }
        break;
    }
    case 2:
    {
        server->printClients();
        break;
    }
    case 3:
    {
        std::cout << "enter client IP:\n";
        std::string clientIP;
        std::getline(std::cin, clientIP);
        std::cout << "enter message to send:\n";
        std::string message;
        std::getline(std::cin, message);

        const auto result = server->sendToClient(clientIP, message.c_str(), message.size());
        if (!result.has_value())
        {
            std::cout << "sending failed: " << result.error() << "\n";
            // return std::unexpected(" Client " + clientIP + " not found ");
        }
        else
        {
            std::cout << "sending succeeded\n";
        }
        break;
    }
    case 4:
    {
        std::cout << "Closing server";
        keepRunning.store(false);
        server->close();
        return true;
    }
    default:
    {
        std::cout << "invalid selection: " << selection << ". selection must be b/w " << minSelection << " and " << maxSelection << "\n";
    }
    }
    return false;
}

int main()
{
    logging::init_from_env();
    LOG_INFO("server starting");

    server = std::make_shared<TcpServer>();

    auto startRet = server->start(65124, 10);
    if (!startRet.has_value())
    {
        std::cerr << "Failed to start server: " << startRet.error() << "\n";
        return EXIT_FAILURE;
    }
    std::cout << "Server setup succeeded on port 65124\n";

    observer1.incomingPacketHandler = onIncomingMsg1;
    observer1.disconnectionHandler = onClientDisconnected;
    observer1.wantedIP = "";
    server->subscribe(observer1);

    std::thread epollThread([]()
                            { Epoll::GetInstance()->Wait(); });

    std::cout << "Starting Epoll event loop...\n";
    // Epoll::GetInstance()->Wait();

    // std::thread acceptThread(acceptClientsLoop);

    bool shouldTerminate = false;
    while (!shouldTerminate)
    {
        printMenu();
        int selection = getMenuSelection();
        if (selection != -1)
        {
            shouldTerminate = handleMenuSelection(selection);
        }
    }
    // if (acceptThread.joinable())
    // {
    //     acceptThread.join();
    // }

    Epoll::GetInstance()->Terminate();
    if (epollThread.joinable())
        epollThread.join();

    std::cout
        << "Server stopped \n";
    return 0;
}

#endif