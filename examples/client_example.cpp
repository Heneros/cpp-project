#ifdef CLIENT_EXAMPLE

#include <csignal>
#include <memory>

#include <fcntl.h>

#include "../include/tcp_client.h"
#include "../include/epoll.h"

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
    int selection = 0;
    std::cin >> selection;
    if (!std::cin)
    {
        throw std::runtime_error("invalid menu input. expected a number, but got something else");
    }
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    return selection;
}

int handleMenuSelection(int selection)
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
        int choice;
        std::cin >> choice;
        std::cin.ignore();

        if (choice == 1)
        {
            std::string msg;
            std::getline(std::cin, msg);
            auto sendRet = client->sendMsg(msg.c_str(), msg.size());
            if (!sendRet.has_value())
                std::cout << "Send error: " << sendRet.error() << "\n";
        }
        else if (choice == 2)
        {
            shouldTerminate = true;
        }
    }

    Epoll::GetInstance()->Terminate();
    if (epollThread.joinable())
        epollThread.join();
    return 0;
}

#endif