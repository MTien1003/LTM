// Module 7 (Giai đoạn 5): Ứng dụng Client 2 luồng cho Sàn đấu giá trực tuyến
// - Luồng chính (main): đọc lệnh người dùng nhập từ bàn phím và gửi lên Server
// - Luồng nhận (RecvThread): liên tục nhận phản hồi & thông báo realtime (BID, BUY_NOW, CANH BAO 1-2-3...)
// Biên dịch: make client  (hoặc gcc client.c net_utils.c -o client -lpthread)
// Chạy: ./client [server_ip] [port]   (mặc định: 127.0.0.1 5555)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include <signal.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

#include "net_utils.h"

int g_running = 1; // cờ trạng thái kết nối với server

void PrintHelp()
{
    printf("\n==================== HUONG DAN LENH DAU GIA ====================\n");
    printf(" [Tai khoan]\n");
    printf("   REGISTER <user> <pass>                : Dang ky tai khoan moi\n");
    printf("   LOGIN <user> <pass>                   : Dang nhap\n");
    printf("   LOGOUT                                : Dang xuat\n");
    printf("   WHOAMI                                : Xem phien hien tai\n");
    printf(" [Phong dau gia]\n");
    printf("   CREATE_ROOM <ten_phong>               : Tao phong (lam chu phong)\n");
    printf("   LIST_ROOMS                            : Xem danh sach phong\n");
    printf("   JOIN_ROOM <room_id>                   : Tham gia phong\n");
    printf("   LEAVE_ROOM                            : Roi khoi phong\n");
    printf("   ROOM_INFO                             : Xem thong tin phong hien tai\n");
    printf(" [Vat pham & Dau gia]\n");
    printf("   ADD_ITEM <ten> <gia_kd> <gia_mua>     : Dang ban vat pham (Chu phong)\n");
    printf("   DELETE_ITEM <item_id>                 : Xoa vat pham PENDING (Chu phong)\n");
    printf("   LIST_ITEMS                            : Xem danh sach vat pham trong phong\n");
    printf("   BID <so_tien>                         : To gia (tang toi thieu 10000)\n");
    printf("   BUY_NOW                               : Mua ngay vat pham dang dau gia\n");
    printf(" [Khac]\n");
    printf("   HELP                                  : Hien lai bang huong dan\n");
    printf("   QUIT                                  : Thoat chuong trinh\n");
    printf("================================================================\n\n");
}

// luồng chạy song song: liên tục lắng nghe mọi thông điệp từ Server và in ra ngay
void* RecvThread(void* arg)
{
    int sock = *((int*)arg);
    free(arg);

    while (g_running == 1)
    {
        char buffer[2048] = { 0 };
        int r = RecvLine(sock, buffer, sizeof(buffer));
        if (r < 0)
        {
            if (g_running == 1)
            {
                printf("\n[SYSTEM] Mat ket noi voi server!\n");
                g_running = 0;
            }
            break;
        }
        // printf("\r[SERVER] %s\n> ", buffer); // tránh dùng \r vì sẽ ghi đè chữ đang gõ dở trong stdin
        printf("\n[SERVER] %s\n", buffer);
        fflush(stdout);
    }

    return NULL;
}

int main(int argc, char** argv)
{
    // bỏ qua SIGPIPE: nếu server đã tắt, SendLine() trả về lỗi để in thông báo thay vì client bị kill
    signal(SIGPIPE, SIG_IGN);

    const char* serverIp = "127.0.0.1";
    int serverPort = 5555;

    if (argc >= 2) serverIp = argv[1];
    if (argc >= 3 && atoi(argv[2]) > 0) serverPort = atoi(argv[2]);

    SOCKADDR_IN saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port = htons(serverPort);
    saddr.sin_addr.s_addr = inet_addr(serverIp);

    int c = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (connect(c, (SOCKADDR*)&saddr, sizeof(SOCKADDR)) != 0)
    {
        printf("Khong the ket noi toi server %s:%d!\n", serverIp, serverPort);
        close(c);
        return 1;
    }

    printf("Da ket noi toi Online Auction Server (%s:%d)\n", serverIp, serverPort);
    PrintHelp();

    // khởi tạo luồng nhận dữ liệu realtime từ Server
    int* arg = (int*)calloc(1, sizeof(int));
    *arg = c;
    pthread_t tid = 0;
    pthread_create(&tid, NULL, RecvThread, arg);

    // luồng chính đọc lệnh từ bàn phím và gửi lên Server
    while (g_running == 1)
    {
        printf("> ");
        fflush(stdout);

        char line[1024] = { 0 };
        if (fgets(line, sizeof(line) - 1, stdin) == NULL)
        {
            break;
        }

        // xóa ký tự xuống dòng ở cuối chuỗi nhập
        while (strlen(line) > 0 && (line[strlen(line) - 1] == '\r' || line[strlen(line) - 1] == '\n'))
        {
            line[strlen(line) - 1] = 0;
        }

        if (strlen(line) == 0)
        {
            continue;
        }

        if (strcmp(line, "HELP") == 0 || strcmp(line, "help") == 0)
        {
            PrintHelp();
            continue;
        }

        if (SendLine(c, line) == 0)
        {
            printf("[SYSTEM] Gui lenh that bai!\n");
            break;
        }

        if (strcmp(line, "QUIT") == 0)
        {
            usleep(200000); // chờ nhận nốt dòng "OK Bye" từ server
            g_running = 0;
            break;
        }
    }

    g_running = 0;
    shutdown(c, SHUT_RDWR);
    close(c);
    pthread_join(tid, NULL);
    return 0;
}
