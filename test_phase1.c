// Chương trình tự động kiểm thử Giai đoạn 1:
// - Test 1: Hiện tượng dính gói TCP (Gửi 2 lệnh "PING\nECHO Xin chao\n" trong cùng 1 lần send)
// - Test 2: Hiện tượng phân mảnh gói TCP (Chia 1 lệnh "ECHO Dau gia truc tuyen\n" thành 3 lần send rời nhau)
// - Test 3: Đóng kết nối bằng lệnh "QUIT\n"
// Biên dịch: gcc test_phase1.c net_utils.c -o test_phase1

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>

#include "net_utils.h"

int main()
{
    SOCKADDR_IN saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port = htons(5555);
    saddr.sin_addr.s_addr = inet_addr("127.0.0.1");

    int c = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connect(c, (SOCKADDR*)&saddr, sizeof(SOCKADDR)) == 0)
    {
        char buffer[1024] = { 0 };

        // Nhận lời chào từ Server
        RecvLine(c, buffer, sizeof(buffer));
        printf("[Server Welcome]: %s\n\n", buffer);

        // --- TEST 1: Dính gói (Sticky packets) ---
        printf("=== TEST 1: Gui 2 lenh dinh nhau trong 1 lan send() ===\n");
        char* sticky = "PING\nECHO Test dinh goi TCP\n";
        Send(c, sticky, strlen(sticky));

        RecvLine(c, buffer, sizeof(buffer));
        printf("Phan hoi 1: %s\n", buffer);

        RecvLine(c, buffer, sizeof(buffer));
        printf("Phan hoi 2: %s\n\n", buffer);

        // --- TEST 2: Phân mảnh gói (Fragmented packets) ---
        printf("=== TEST 2: Gui 1 lenh bi cat lam 3 manh ===\n");
        Send(c, "EC", 2);
        usleep(100000); // nghỉ 0.1 giây
        Send(c, "HO Test phan ", 13);
        usleep(100000);
        Send(c, "manh goi TCP\n", 13);

        RecvLine(c, buffer, sizeof(buffer));
        printf("Phan hoi ghep manh: %s\n\n", buffer);

        // --- TEST 3: Gửi lệnh QUIT ---
        printf("=== TEST 3: Gui lenh QUIT ===\n");
        SendLine(c, "QUIT");
        RecvLine(c, buffer, sizeof(buffer));
        printf("Phan hoi QUIT: %s\n", buffer);

        close(c);
    }else
    {
        printf("Failed to connect to server at 127.0.0.1:5555!\n");
        close(c);
    }
    return 0;
}
