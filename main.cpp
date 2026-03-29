#include <iostream>
#include <string>
#include <cstring>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/event.h>

void set_nonblocking(int socket)
{
    int flags = fcntl(socket, F_GETFL, 0);
if (flags == -1) {
    // Обработка ошибки
}
fcntl(socket, F_SETFL, flags | O_NONBLOCK);
}

int main(int argc, char ** argv)
{
    if(argc < 3)
    {
        std::cout << "./main ip port";
        return 1;
    }
    char* currentIp = argv[1];

    int port = std::stoi(argv[2]);

    const char* multicast_ip = "224.0.0.1";
    

    int UDPSendSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    set_nonblocking(UDPSendSocket);


    struct sockaddr_in send_addr;
    memset(&send_addr, 0, sizeof(send_addr));
    inet_pton(AF_INET, currentIp, &send_addr.sin_addr);
    send_addr.sin_family = AF_INET;
    send_addr.sin_port = htons(port);
    int opt = 1;
    setsockopt(UDPSendSocket, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
    bind(UDPSendSocket,(sockaddr*)&send_addr, sizeof(send_addr));    
    if(setsockopt(UDPSendSocket, IPPROTO_IP, IP_MULTICAST_IF, &send_addr.sin_addr, sizeof(send_addr.sin_addr)) < 0){
        std::cerr << "SOME ERROR WITH SETSOCKOPT on send";
        return 1;
    }
    


    int UDPRecvSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    set_nonblocking(UDPRecvSocket);

    struct sockaddr_in multicast_addr;
    memset(&multicast_addr, 0, sizeof(multicast_addr));
    inet_pton(AF_INET, multicast_ip, &multicast_addr.sin_addr);
    multicast_addr.sin_family = AF_INET;
    multicast_addr.sin_port = htons(port);
    
    struct sockaddr_in recv_addr = multicast_addr;
    recv_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    setsockopt(UDPRecvSocket, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
    bind(UDPRecvSocket, (sockaddr*)&recv_addr, sizeof(recv_addr));



    struct ip_mreq mreq;
    inet_pton(AF_INET, multicast_ip, &mreq.imr_multiaddr.s_addr);
    inet_pton(AF_INET, currentIp, &mreq.imr_interface.s_addr);
    if (setsockopt(UDPRecvSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) < 0) {
        std::cerr << "SOME ERROR WITH SETSOCKOPT";
        return 1;
    }


    int kq = kqueue();
    struct kevent subs[4], event_list[4];

    EV_SET(&subs[0], UDPSendSocket, EVFILT_READ, EV_ADD, 0, 0, NULL);
    EV_SET(&subs[1], UDPRecvSocket, EVFILT_READ, EV_ADD, 0, 0, NULL);
    EV_SET(&subs[2], STDIN_FILENO, EVFILT_READ, EV_ADD | EV_ENABLE, 0, 0, NULL);
    kevent(kq, subs, 3, NULL, 0, 0);
    while(1)
    {
        int n = kevent(kq, NULL, 0, event_list, 3, 0);
        for(int i = 0; i < n; i++){
            int fd = event_list[i].ident;

            if(fd == STDIN_FILENO)
            {
                std::string input;
                std::getline(std::cin, input);
                sendto(UDPSendSocket, input.data(), input.size(), 0, (sockaddr*)&multicast_addr, sizeof(multicast_addr));
            }
            else if(fd == UDPRecvSocket)
            {
                char buff[1024];
                memset(buff, 0, sizeof(buff));
                struct sockaddr_in recv;
                memset(&recv, 0, sizeof(recv));

                char ip_str[INET_ADDRSTRLEN];
                socklen_t recv_len = sizeof(recv);
                recvfrom(UDPRecvSocket, buff, sizeof(buff), 0, (sockaddr*)&recv, &recv_len);
                inet_ntop(AF_INET, &recv.sin_addr, ip_str, INET_ADDRSTRLEN);
                int port = ntohs(recv.sin_port);
                std::string message = (std::string)ip_str + " " + std::to_string(port) + ": " + (std::string)buff;
                
                std::cout << message << std::endl;
            }
        }
    }

}