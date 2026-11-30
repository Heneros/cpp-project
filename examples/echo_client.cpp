#include <iostream>
#include <string>
#include <vector>

#include "../include/epoll.h"
#include "../include/connector.h"

class EchoConnector : public Connector
{
public:
    void OnRecv(std::vector<Byte> data) override
    {
        std::string str(data.begin(), data.end());
        std::cout << "Receive " << data.size() << " bytes: ";
        std::cout << str << std::endl;

        Epoll::GetInstance()->Terminate();
    }
};

int main(
    [[maybe_unused]] int argc,
    [[maybe_unused]] char *argv[],
    [[maybe_unused]] char *envp[])
{
    auto p_connector = std::make_shared<EchoConnector>();
    Epoll::GetInstance()->Join(p_connector->Sock(), p_connector);
    auto msg = std::string("Hello World");
    std::vector<Byte> data(msg.data(), msg.data() + msg.size());
    std::cout << "Send " << data.size() << " bytes: ";
    std::cout << data.data() << std::endl
              << std::endl;
    p_connector->Enqueue(data);

    p_connector->Bind("127.0.0.1", 30018);
    p_connector->Connect("127.0.0.1", 8000);

    
    Epoll::GetInstance()->Wait();

    Epoll::GetInstance()->Leave(p_connector->Sock());
}