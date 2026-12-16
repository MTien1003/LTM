// Chương trình tự động kiểm thử Giai đoạn 4 (Vật phẩm, Xóa vật phẩm, Tố giá & Mua ngay)
// Biên dịch: make test_phase4  (hoặc gcc test_phase4.c net_utils.c -o test_phase4)
// Chạy: ./test_phase4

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

void ReadLinePrint(int c, const char* label)
{
    char res[1024] = { 0 };
    if (RecvLine(c, res, sizeof(res)) >= 0)
    {
        printf("[%s] <<< %s\n", label, res);
    }
}

void SendListItems(int c, const char* label)
{
    char res[1024] = { 0 };
    printf("[%s] >>> LIST_ITEMS\n", label);
    SendLine(c, "LIST_ITEMS");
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
    int c1 = ConnectClient(); // Alice (Chủ phòng)
    int c2 = ConnectClient(); // Bob (Người mua)
    if (c1 < 0 || c2 < 0)
    {
        printf("Khong the ket noi toi server 127.0.0.1:5555!\n");
        return 1;
    }

    printf("=== BUOC 1: Dang nhap Alice & Bob, Alice tao phong ===\n");
    SendAndPrint(c1, "Alice", "REGISTER alice 123");
    SendAndPrint(c1, "Alice", "LOGIN alice 123");
    SendAndPrint(c1, "Alice", "CREATE_ROOM CongNghe");

    SendAndPrint(c2, "Bob", "REGISTER bob 123");
    SendAndPrint(c2, "Bob", "LOGIN bob 123");
    SendAndPrint(c2, "Bob", "JOIN_ROOM 1");
    ReadLinePrint(c1, "Alice (Realtime)"); // Alice nhận NOTIFY Bob vào phòng

    printf("\n=== TEST 1: Kiem tra quyen dang ban & them 3 vat pham ===\n");
    SendAndPrint(c2, "Bob", "ADD_ITEM TaiNghe 50000 100000"); // kỳ vọng ERR PERMISSION_DENIED

    // Alice thêm vật phẩm 1 -> tự động ACTIVE và broadcast cả phòng
    printf("[Alice] >>> ADD_ITEM iPhone15 100000 500000\n");
    SendLine(c1, "ADD_ITEM iPhone15 100000 500000");
    ReadLinePrint(c1, "Alice (Broadcast)");
    ReadLinePrint(c1, "Alice (Response)");
    ReadLinePrint(c2, "Bob (Broadcast)");
    printf("\n");

    // Alice thêm vật phẩm 2 và 3 -> ở trạng thái PENDING
    SendAndPrint(c1, "Alice", "ADD_ITEM MacBook 200000 800000");
    SendAndPrint(c1, "Alice", "ADD_ITEM AirPods 50000 150000");
    SendListItems(c2, "Bob");

    printf("=== TEST 2: Xoa vat pham (chan xoa ACTIVE, cho xoa PENDING) ===\n");
    SendAndPrint(c1, "Alice", "DELETE_ITEM 1"); // đang ACTIVE -> ERR ITEM_CANNOT_DELETE
    SendAndPrint(c1, "Alice", "DELETE_ITEM 2"); // đang PENDING -> OK ITEM_DELETED
    SendListItems(c1, "Alice");

    printf("=== TEST 3: To gia (BID) - chan gia < +10.000, cho phep >= +10.000 ===\n");
    SendAndPrint(c2, "Bob", "BID 105000"); // lỗi: phải >= 110000

    printf("[Bob] >>> BID 120000\n");
    SendLine(c2, "BID 120000");
    ReadLinePrint(c2, "Bob (Broadcast)");
    ReadLinePrint(c2, "Bob (Response)");
    ReadLinePrint(c1, "Alice (Broadcast)");
    printf("\n");

    printf("=== TEST 4: Mua truc tiep (BUY_NOW) & tu dong chuyen sang vat pham tiep theo ===\n");
    printf("[Bob] >>> BUY_NOW\n");
    SendLine(c2, "BUY_NOW");
    ReadLinePrint(c2, "Bob (Broadcast Sold)");
    ReadLinePrint(c2, "Bob (Broadcast Next Item)");
    ReadLinePrint(c2, "Bob (Response)");
    ReadLinePrint(c1, "Alice (Broadcast Sold)");
    ReadLinePrint(c1, "Alice (Broadcast Next Item)");
    printf("\n");

    SendListItems(c1, "Alice");

    SendAndPrint(c1, "Alice", "QUIT");
    SendAndPrint(c2, "Bob", "QUIT");

    close(c1);
    close(c2);
    return 0;
}
