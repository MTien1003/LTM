// Chương trình tự động kiểm thử Giai đoạn 3 (Quản lý phòng & Kiểm soát quyền truy cập)
// Biên dịch: gcc test_phase3.c net_utils.c -o test_phase3
// Chạy: ./test_phase3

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

void SendListRoomsAndPrint(int c, const char* label)
{
    char res[1024] = { 0 };
    printf("[%s] >>> LIST_ROOMS\n", label);
    SendLine(c, "LIST_ROOMS");
    while (0 == 0)
    {
        if (RecvLine(c, res, sizeof(res)) < 0)
        {
            break;
        }
        printf("[%s] <<< %s\n", label, res);
        if (strcmp(res, "END_LIST") == 0)
        {
            break;
        }
    }
    printf("\n");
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

    printf("=== TEST 1: Kiem soat quyen truy cap khi CHUA dang nhap ===\n");
    SendAndPrint(c1, "Client 1", "CREATE_ROOM PhongA");
    SendAndPrint(c1, "Client 1", "LIST_ROOMS");
    SendAndPrint(c1, "Client 1", "JOIN_ROOM 1");

    printf("=== TEST 2: Dang ky & Dang nhap 2 tai khoan alice va bob ===\n");
    SendAndPrint(c1, "Client 1", "REGISTER alice 123");
    SendAndPrint(c1, "Client 1", "LOGIN alice 123");
    SendAndPrint(c2, "Client 2", "REGISTER bob 123");
    SendAndPrint(c2, "Client 2", "LOGIN bob 123");

    printf("=== TEST 3: Alice tao phong dau gia & kiem tra khong duoc vao 2 phong cung luc ===\n");
    SendAndPrint(c1, "Alice", "CREATE_ROOM DienThoai");
    SendAndPrint(c1, "Alice", "WHOAMI");
    SendAndPrint(c1, "Alice", "CREATE_ROOM Laptop"); // ky vong ERR ALREADY_IN_ROOM

    printf("=== TEST 4: Bob liet ke phong & tham gia phong 1 ===\n");
    SendListRoomsAndPrint(c2, "Bob");
    SendAndPrint(c2, "Bob", "JOIN_ROOM 1");

    // Alice se nhan duoc thong bao realtime (NOTIFY) khi Bob vao phong
    char notify[1024] = { 0 };
    RecvLine(c1, notify, sizeof(notify));
    printf("[Alice (Realtime)] <<< %s\n\n", notify);

    printf("=== TEST 5: Bob xem ROOM_INFO, thu tham gia phong khac khi chua roi phong ===\n");
    SendAndPrint(c2, "Bob", "ROOM_INFO");
    SendAndPrint(c2, "Bob", "JOIN_ROOM 999"); // ky vong ERR ALREADY_IN_ROOM

    printf("=== TEST 6: Bob roi phong 1 va thu vao phong khong ton tai ===\n");
    SendAndPrint(c2, "Bob", "LEAVE_ROOM");
    RecvLine(c1, notify, sizeof(notify));
    printf("[Alice (Realtime)] <<< %s\n\n", notify);

    SendAndPrint(c2, "Bob", "JOIN_ROOM 999"); // ky vong ERR ROOM_NOT_FOUND

    SendAndPrint(c1, "Alice", "QUIT");
    SendAndPrint(c2, "Bob", "QUIT");

    close(c1);
    close(c2);
    return 0;
}
