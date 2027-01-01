#ifdef CLIENT_EXAMPLE

#include <csignal>
#include <memory>

#include <fcntl.h>

#include "tcp_client.h"
#include "epoll.h"

std::shared_ptr<TcpClient> client;

void onDisconnection(const std::string &reason)
{
    std::cout << "Server disconnected: " << reason << "\n";
}
void printMenu()
{
    std::cout << "select one of the following options: \n"
              << "1. send message to server\n"
              << "2. close client and exit\n";
}

void onIncomingMsg(std::shared_ptr<std::vector<char>> msg)
{
    std::string text(msg->begin(), msg->end());
    std::cout << "Got msg from server: " << text << "\n";
    // printMenu();
}

int getMenuSelection()
{
    std::string line;
    std::cout << "select one of the following options: \n"
              << "1. send message to server\n"
              << "2. close client and exit\n"
              << "> ";
    // int selection = 0;
    // std::cin >> selection;
    // if (!std::cin)
    // {
    //     throw std::runtime_error("invalid menu input. expected a number, but got something else");
    // }
    if (!std::getline(std::cin, line))
    {
        return 2;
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
        std::cout << "Invalid input. Please enter a number (1 or 2).\n";
        return -1;
    }
    // std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    // return line;
}

bool handleMenuSelection(int selection)
{
    static const int minSelection = 1;
    static const int maxSelection = 2;
    if (selection < minSelection || selection > maxSelection)
    {
        std::cout << "invalid selection: " << selection << ". selection must be b/w " << minSelection << " and " << maxSelection << "\n";
        return false;
    }
    switch (selection)
    {
    case 1:
    {
        std::cout << "enter message to send:\n";
        std::cout << "Total actions made by client: "
                  << client->getActionsCount() << "\n";
        std::string message;
        ///  std::cin >> message;
        std::getline(std::cin, message);
        if (message.empty())
        {
            std::cout << "Message is empty, nothing to send.\n";
            break;
        }
        auto sendRet = client->sendMsg(message.c_str(), message.size());
        if (!sendRet.has_value())
            std::cout << "Send error: " << sendRet.error() << "\n";
        break;
    }
    case 2:
    { // close client
        auto closeResult = client->close();
        if (!closeResult.has_value())
        {
            std::cout << "closing client failed: " << closeResult.error() << "\n";
        }

        std::cout << "closed client successfully\n";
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
    client = std::make_shared<TcpClient>();
    // signal(SIGINT, sig_exit);
    client_observer_t observer;
    observer.incomingPacketHandler = onIncomingMsg;
    observer.disconnectionHandler = onDisconnection;
    client->subscribe(observer);

    auto connectRet = client->connectTo("127.0.0.1", 65124);
    if (!connectRet.has_value())
    {
        std::cout << "Failed to connect: " << connectRet.error() << "\n";
        return 1;
    }
    std::cout << "Connected!\n";

    std::thread epollThread([]()
                            { Epoll::GetInstance()->Wait(); });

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

    std::cout << "Shutting down client...\n";
    Epoll::GetInstance()->Terminate();
    if (epollThread.joinable())
        epollThread.join();
    return 0;
}

#endif