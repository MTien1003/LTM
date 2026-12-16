// GIAI ĐOẠN 1: KHUNG SERVER ĐA LUỒNG + XỬ LÝ TRUYỀN DÒNG + GHI LOG HOẠT ĐỘNG
// GIAI ĐOẠN 2: ĐĂNG KÝ, ĐĂNG NHẬP & QUẢN LÝ PHIÊN (SESSION)
// Biên dịch: gcc server.c net_utils.c logger.c auth.c -o server -lpthread
// Chạy: ./server

#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>

#include "net_utils.h"
#include "logger.h"
#include "auth.h"

// thông tin kết nối của mỗi client truyền vào luồng
typedef struct
{
    int sock;
    char ip[64];
    int port;
} CLIENT_ARG;

// ==================== [PHASE 1: Quản lý danh sách socket cơ bản] ====================
// (Sang Phase 2 được nâng cấp thành mảng g_sessions trong auth.c nên comment lại)
// int* g_clients = NULL;
// int g_count = 0;
// pthread_mutex_t* g_clientMutex = NULL;
//
// // thêm socket client vào danh sách quản lý chung
// void AddClient(int c)
// {
//     pthread_mutex_lock(g_clientMutex);
//     g_clients = (int*)realloc(g_clients, (g_count + 1) * sizeof(int));
//     g_clients[g_count++] = c;
//     pthread_mutex_unlock(g_clientMutex);
// }
//
// // xóa socket client khỏi danh sách khi ngắt kết nối
// void RemoveClient(int c)
// {
//     pthread_mutex_lock(g_clientMutex);
//     for (int i = 0; i < g_count; i++)
//     {
//         if (g_clients[i] == c)
//         {
//             for (int j = i; j < g_count - 1; j++)
//             {
//                 g_clients[j] = g_clients[j + 1];
//             }
//             g_count--;
//             break;
//         }
//     }
//     pthread_mutex_unlock(g_clientMutex);
// }
// ====================================================================================

// luồng phục vụ riêng từng client
void *ClientThread(void *arg)
{
    CLIENT_ARG client = *((CLIENT_ARG *)arg);
    free(arg);
    arg = NULL;

    int c = client.sock;
    AddSession(c, client.ip, client.port); // [Phase 2] thêm phiên làm việc cho client

    WriteLog("CONNECT: Client %s:%d connected (socket=%d)", client.ip, client.port, c);
    // SendLine(c, "OK Welcome to Online Auction Server (Phase 1)"); // [Phase 1]
    SendLine(c, "OK Welcome to Online Auction Server (Phase 2: Auth & Session)");

    while (0 == 0)
    {
        char buffer[1024] = {0};
        int r = RecvLine(c, buffer, sizeof(buffer));
        if (r >= 0)
        {
            // bỏ qua dòng trống
            if (strlen(buffer) == 0)
            {
                continue;
            }

            WriteLog("RECV [socket=%d, %s:%d]: %s", c, client.ip, client.port, buffer);

            char cmd[1024] = {0};
            // sscanf(buffer, "%s", cmd); // [Phase 1]
            char arg1[1024] = {0};
            char arg2[1024] = {0};
            char extra[1024] = {0};
            int n = sscanf(buffer, "%s%127s%127s%s", cmd, arg1, arg2, extra);

            // ==================== [PHASE 2: Đăng ký, Đăng nhập & Phiên] ====================
            // 1. Lệnh REGISTER <username> <password>
            if (strcmp(cmd, "REGISTER") == 0)
            {
                if (n != 3)
                {
                    SendLine(c, "ERR SYNTAX Usage: REGISTER <username> <password>");
                    WriteLog("SEND [socket=%d]: ERR SYNTAX REGISTER", c);
                }
                else
                {
                    int res = RegisterAccount(arg1, arg2);
                    if (res == 1)
                    {
                        SendLine(c, "OK REGISTER_SUCCESS Dang ky tai khoan thanh cong");
                        WriteLog("AUTH [socket=%d]: Registered new user '%s'", c, arg1);
                    }
                    else
                    {
                        SendLine(c, "ERR ACCOUNT_EXISTS Tai khoan da ton tai");
                        WriteLog("AUTH [socket=%d]: Register failed, user '%s' exists", c, arg1);
                    }
                }
            }
            // 2. Lệnh LOGIN <username> <password>
            else if (strcmp(cmd, "LOGIN") == 0)
            {
                if (n != 3)
                {
                    SendLine(c, "ERR SYNTAX Usage: LOGIN <username> <password>");
                    WriteLog("SEND [socket=%d]: ERR SYNTAX LOGIN", c);
                }
                else
                {
                    int res = LoginSession(c, arg1, arg2);
                    if (res == 1)
                    {
                        char msg[1024] = {0};
                        sprintf(msg, "OK LOGIN_SUCCESS Xin chao %s", arg1);
                        SendLine(c, msg);
                        WriteLog("AUTH [socket=%d]: User '%s' logged in successfully", c, arg1);
                    }
                    else if (res == -1)
                    {
                        SendLine(c, "ERR ALREADY_LOGGED_IN Phien nay da dang nhap roi");
                        WriteLog("AUTH [socket=%d]: Login rejected (session already logged in)", c);
                    }
                    else if (res == -2)
                    {
                        SendLine(c, "ERR USER_NOT_FOUND Tai khoan khong ton tai");
                        WriteLog("AUTH [socket=%d]: Login failed (user '%s' not found)", c, arg1);
                    }
                    else if (res == -3)
                    {
                        SendLine(c, "ERR WRONG_PASSWORD Sai mat khau");
                        WriteLog("AUTH [socket=%d]: Login failed (wrong password for '%s')", c, arg1);
                    }
                    else if (res == -4)
                    {
                        SendLine(c, "ERR USER_ALREADY_ONLINE Tai khoan dang dang nhap o noi khac");
                        WriteLog("AUTH [socket=%d]: Login rejected ('%s' already online)", c, arg1);
                    }
                }
            }
            // 3. Lệnh LOGOUT
            else if (strcmp(cmd, "LOGOUT") == 0)
            {
                char username[128] = {0};
                int res = LogoutSession(c, username);
                if (res == 1)
                {
                    SendLine(c, "OK LOGOUT_SUCCESS Da dang xuat thanh cong");
                    WriteLog("AUTH [socket=%d]: User '%s' logged out", c, username);
                }
                else
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                    WriteLog("AUTH [socket=%d]: Logout failed (not logged in)", c);
                }
            }
            // 4. Lệnh WHOAMI (kiểm tra thông tin phiên hiện tại)
            else if (strcmp(cmd, "WHOAMI") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 1 && session.isLoggedIn == 1)
                {
                    char msg[1024] = {0};
                    sprintf(msg, "OK SESSION user=%s room=%d", session.username, session.roomId);
                    SendLine(c, msg);
                }
                else
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
            }
            // ==================== [PHASE 1: Các lệnh test truyền dòng] ====================
            else if (strcmp(cmd, "PING") == 0)
            {
                SendLine(c, "OK PONG");
                WriteLog("SEND [socket=%d]: OK PONG", c);
            }
            else if (strcmp(cmd, "ECHO") == 0)
            {
                char response[1024] = {0};
                if (strlen(buffer) > 5)
                {
                    sprintf(response, "OK %s", buffer + 5);
                }
                else
                {
                    strcpy(response, "OK");
                }
                SendLine(c, response);
                WriteLog("SEND [socket=%d]: %s", c, response);
            }
            else if (strcmp(cmd, "QUIT") == 0)
            {
                SendLine(c, "OK Bye");
                WriteLog("SEND [socket=%d]: OK Bye", c);
                break;
            }
            else
            {
                SendLine(c, "ERR INVALID_COMMAND");
                WriteLog("SEND [socket=%d]: ERR INVALID_COMMAND", c);
            }
        }
        else
        {
            break;
        }
    }

    WriteLog("DISCONNECT: Client %s:%d disconnected (socket=%d)", client.ip, client.port, c);
    // RemoveClient(c); // [Phase 1]
    RemoveSession(c); // [Phase 2]
    close(c);
    return NULL;
}

int main()
{
    InitLogger();
    // g_clientMutex = (pthread_mutex_t*)calloc(1, sizeof(pthread_mutex_t)); // [Phase 1]
    // pthread_mutex_init(g_clientMutex, NULL);                              // [Phase 1]
    InitAuth(); // [Phase 2]

    SOCKADDR_IN saddr;
    saddr.sin_family = AF_INET;
    saddr.sin_port = htons(5555);
    saddr.sin_addr.s_addr = inet_addr("0.0.0.0");

    int s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    // cho phép bind lại cổng 5555 ngay sau khi tắt server
    int opt = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    int ec = bind(s, (SOCKADDR *)&saddr, sizeof(SOCKADDR));
    if (ec == 0)
    {
        listen(s, 32);
        WriteLog("START: Auction Server listening on port 5555...");

        while (0 == 0)
        {
            SOCKADDR_IN caddr;
            socklen_t clen = sizeof(SOCKADDR_IN);
            int c = accept(s, (SOCKADDR *)&caddr, &clen);
            if (c >= 0)
            {
                // AddClient(c); // [Phase 1]

                CLIENT_ARG *arg = (CLIENT_ARG *)calloc(1, sizeof(CLIENT_ARG));
                arg->sock = c;
                strcpy(arg->ip, inet_ntoa(caddr.sin_addr));
                arg->port = ntohs(caddr.sin_port);

                pthread_t tid = 0;
                pthread_create(&tid, NULL, ClientThread, arg);
                pthread_detach(tid); // tự động thu hồi tài nguyên luồng khi kết thúc
            }
        }
    }
    else
    {
        WriteLog("ERROR: Failed to bind port 5555!");
        close(s);
    }

    // pthread_mutex_destroy(g_clientMutex); // [Phase 1]
    // free(g_clientMutex);                  // [Phase 1]
    CloseAuth(); // [Phase 2]
    CloseLogger();
    return 0;
}
