// Chương trình tự động kiểm thử Giai đoạn 2 (Đăng ký, Đăng nhập & Quản lý phiên)
// Biên dịch: gcc test_phase2.c net_utils.c -o test_phase2
// Chạy: ./test_phase2

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>

#include "net_utils.h"

int ConnectClient()
{
    SOCKADDR_IN saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port = htons(5555);
    saddr.sin_addr.s_addr = inet_addr("127.0.0.1");

    int c = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connect(c, (SOCKADDR*)&saddr, sizeof(SOCKADDR)) == 0)
    {
        char welcome[1024] = { 0 };
        RecvLine(c, welcome, sizeof(welcome));
        return c;
    }
    close(c);
    return -1;
}

void SendAndPrint(int c, const char* label, char* cmd)
{
    char res[1024] = { 0 };
    printf("[%s] >>> %s\n", label, cmd);
    SendLine(c, cmd);
    RecvLine(c, res, sizeof(res));
    printf("[%s] <<< %s\n\n", label, res);
}

int main()
{
    int c1 = ConnectClient();
    int c2 = ConnectClient();
    if (c1 < 0 || c2 < 0)
    {
        printf("Khong the ket noi toi server 127.0.0.1:5555!\n");
        return 1;
    }

    printf("=== TEST 1: Dang ky tai khoan moi va kiem tra trung tai khoan ===\n");
    SendAndPrint(c1, "Client 1", "REGISTER alice 123456");
    SendAndPrint(c1, "Client 1", "REGISTER alice 999999"); // kỳ vọng báo lỗi trùng tài khoản

    printf("=== TEST 2: Dang nhap sai mat khau & tai khoan khong ton tai ===\n");
    SendAndPrint(c1, "Client 1", "LOGIN unknown_user 123456");
    SendAndPrint(c1, "Client 1", "LOGIN alice wrongpass");

    printf("=== TEST 3: Dang nhap thanh cong & kiem tra WHOAMI ===\n");
    SendAndPrint(c1, "Client 1", "LOGIN alice 123456");
    SendAndPrint(c1, "Client 1", "WHOAMI");

    printf("=== TEST 4: Chan 1 tai khoan dang nhap tren 2 client cung luc ===\n");
    SendAndPrint(c2, "Client 2", "LOGIN alice 123456"); // kỳ vọng ERR USER_ALREADY_ONLINE

    printf("=== TEST 5: Dang xuat o Client 1, sau do dang nhap lai o Client 2 ===\n");
    SendAndPrint(c1, "Client 1", "LOGOUT");
    SendAndPrint(c2, "Client 2", "LOGIN alice 123456"); // bây giờ Client 2 sẽ đăng nhập được

    SendAndPrint(c1, "Client 1", "QUIT");
    SendAndPrint(c2, "Client 2", "QUIT");

    close(c1);
    close(c2);
    return 0;
}
