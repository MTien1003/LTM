// Chương trình tự động kiểm thử Giai đoạn 5 (Timer đếm ngược + Cảnh báo 3 lần + Tự chốt phiên)
// LƯU Ý: Hãy chạy server ở chế độ test nhanh trước:  ./server 4 2
//        (4 giây chờ sau mỗi lần đặt giá, 2 giây giữa mỗi lần cảnh báo)
// Biên dịch: make test_phase5
// Chạy: ./test_phase5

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
    printf("[%s] <<< %s\n", label, res);
}

void ReadLinePrint(int c, const char* label)
{
    char res[1024] = { 0 };
    if (RecvLine(c, res, sizeof(res)) >= 0)
    {
        printf("[%s] <<< %s\n", label, res);
    }
}

int main()
{
    printf("=== TEST GIAI DOAN 5: TIMER DEM NGUOC & CANH BAO 3 LAN ===\n");
    printf("(Dam bao server dang chay voi che do nhanh: ./server 4 2)\n\n");

    int c1 = ConnectClient(); // Alice (Chủ phòng)
    int c2 = ConnectClient(); // Bob (Người mua)
    if (c1 < 0 || c2 < 0)
    {
        printf("Khong the ket noi toi server 127.0.0.1:5555!\n");
        return 1;
    }

    SendAndPrint(c1, "Alice", "REGISTER alice 123");
    SendAndPrint(c1, "Alice", "LOGIN alice 123");
    SendAndPrint(c1, "Alice", "CREATE_ROOM PhongTimer");

    SendAndPrint(c2, "Bob", "REGISTER bob 123");
    SendAndPrint(c2, "Bob", "LOGIN bob 123");
    SendAndPrint(c2, "Bob", "JOIN_ROOM 1");
    ReadLinePrint(c1, "Alice (Notify)");

    printf("\n--- Alice them 2 vat pham (DongHo -> ACTIVE, KinhMat -> PENDING) ---\n");
    SendLine(c1, "ADD_ITEM DongHo 100000 500000");
    ReadLinePrint(c1, "Alice (Broadcast)");
    ReadLinePrint(c1, "Alice (Response)");
    ReadLinePrint(c2, "Bob (Broadcast)");

    SendAndPrint(c1, "Alice", "ADD_ITEM KinhMat 50000 200000");

    printf("\n--- Bob dat gia 120000 cho DongHo ---\n");
    SendLine(c2, "BID 120000");
    ReadLinePrint(c2, "Bob (Broadcast)");
    ReadLinePrint(c2, "Bob (Response)");
    ReadLinePrint(c1, "Alice (Broadcast)");

    printf("\n--- Cho Server phat CANH BAO LAN 1, sau do Bob dat gia moi 150000 de TEST RESET TIMER ---\n");
    ReadLinePrint(c2, "Bob (Timer)"); // nhận CANH BAO LAN 1
    ReadLinePrint(c1, "Alice (Timer)");

    printf("\n--- Bob tra gia cao hon (150000) -> Timer phai RESET ve 0! ---\n");
    SendLine(c2, "BID 150000");
    ReadLinePrint(c2, "Bob (Broadcast)");
    ReadLinePrint(c2, "Bob (Response)");
    ReadLinePrint(c1, "Alice (Broadcast)");

    printf("\n--- Khong ai dat gia nua -> Cho du 3 lan canh bao + CHOT PHIEN + TU DONG MO KinhMat ---\n");
    // 3 lần cảnh báo + 1 thông báo chốt phiên + 1 thông báo mở vật phẩm kế tiếp = 5 dòng broadcast
    for (int i = 0; i < 5; i++)
    {
        ReadLinePrint(c2, "Bob (Timer)");
        ReadLinePrint(c1, "Alice (Timer)");
    }

    printf("\n=== HOAN THANH TEST PHASE 5 ===\n");
    SendAndPrint(c1, "Alice", "QUIT");
    SendAndPrint(c2, "Bob", "QUIT");

    close(c1);
    close(c2);
    return 0;
}
