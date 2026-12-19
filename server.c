// GIAI ĐOẠN 1: KHUNG SERVER ĐA LUỒNG + XỬ LÝ TRUYỀN DÒNG + GHI LOG HOẠT ĐỘNG
// GIAI ĐOẠN 2: ĐĂNG KÝ, ĐĂNG NHẬP & QUẢN LÝ PHIÊN (SESSION)
// GIAI ĐOẠN 3: QUẢN LÝ PHÒNG ĐẤU GIÁ & KIỂM SOÁT QUYỀN TRUY CẬP
// GIAI ĐOẠN 4: QUẢN LÝ VẬT PHẨM, TỐ GIÁ (BID) & MUA TRỰC TIẾP (BUY_NOW)
// GIAI ĐOẠN 5: LUỒNG TIMER ĐẾM NGƯỢC 3 PHÚT (CẢNH BÁO 3 LẦN) & HOÀN THIỆN CLIENT
// Biên dịch: make  (hoặc gcc server.c net_utils.c logger.c auth.c room.c auction.c -o server -lpthread)
// Chạy mặc định (3 phút / 10 giây cảnh báo): ./server
// Chạy chế độ test nhanh (ví dụ 10s / 3s):   ./server 10 3

#include <stdio.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

#include "net_utils.h"
#include "logger.h"
#include "auth.h"
#include "room.h"    // [Phase 3]
#include "auction.h" // [Phase 4]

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
    // SendLine(c, "OK Welcome to Online Auction Server (Phase 2: Auth & Session)"); // [Phase 2]
    // SendLine(c, "OK Welcome to Online Auction Server (Phase 3: Room & Access Control)"); // [Phase 3]
    // SendLine(c, "OK Welcome to Online Auction Server (Phase 4: Items, Bid & Buy Now)"); // [Phase 4]
    SendLine(c, "OK Welcome to Online Auction Server (Phase 5: Complete with Auction Timer)");

    while (0 == 0)
    {
        char buffer[1024] = {0};
        int r = RecvLine(c, buffer, sizeof(buffer));
        if (r >= 0)
        {
            // bỏ qua nếu client gửi dòng trống
            if (strlen(buffer) == 0)
            {
                continue;
            }

            WriteLog("RECV [socket=%d, %s:%d]: %s", c, client.ip, client.port, buffer);

            char cmd[1024] = {0};
            // sscanf(buffer, "%s", cmd); // [Phase 1]
            char arg1[1024] = {0};
            char arg2[1024] = {0};
            char arg3[128] = {0}; // [Phase 4] thêm arg3 cho lệnh ADD_ITEM <name> <start> <buy_now>
            char extra[1024] = {0};
            // int n = sscanf(buffer, "%s%127s%127s%s", cmd, arg1, arg2, extra); // [Phase 2-3]
            int n = sscanf(buffer, "%127s%127s%127s%127s%127s", cmd, arg1, arg2, arg3, extra);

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
                        char msg[1280] = {0};
                        snprintf(msg, sizeof(msg), "OK LOGIN_SUCCESS Xin chao %s", arg1);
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
                CLIENT_SESSION curSession;
                if (GetSession(c, &curSession) == 1 && curSession.isLoggedIn == 1 && curSession.roomId != -1)
                {
                    // chặn đăng xuất nếu đang là người giữ giá cao nhất của vật phẩm đang đấu giá
                    if (IsHighestBidder(curSession.roomId, curSession.username) == 1)
                    {
                        SendLine(c, "ERR CANNOT_LOGOUT Ban dang giu gia cao nhat, khong the dang xuat luc nay");
                        WriteLog("AUTH [socket=%d]: User '%s' logout denied (highest bidder in room %d)", c, curSession.username, curSession.roomId);
                        continue;
                    }
                    // nếu không phải người giữ giá cao nhất -> tự động rời phòng trước khi đăng xuất
                    LeaveRoom(c, curSession.username, curSession.roomId);
                    WriteLog("ROOM [socket=%d]: User '%s' auto-left room %d on logout", c, curSession.username, curSession.roomId);
                }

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
            // ==================== [PHASE 3: Quản lý Phòng & Kiểm soát quyền] ====================
            // 5. Lệnh CREATE_ROOM <ten_phong>: tạo phòng mới (phải đăng nhập & chưa ở phòng nào)
            else if (strcmp(cmd, "CREATE_ROOM") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban phai dang nhap truoc khi tao phong");
                    WriteLog("ROOM [socket=%d]: CreateRoom denied (not logged in)", c);
                }
                else if (session.roomId != -1) // chặn nếu đã ở trong 1 phòng khác
                {
                    char msg[256] = {0};
                    sprintf(msg, "ERR ALREADY_IN_ROOM Ban dang o trong phong %d, hay LEAVE_ROOM truoc", session.roomId);
                    SendLine(c, msg);
                    WriteLog("ROOM [socket=%d]: User '%s' CreateRoom denied (already in room %d)", c, session.username, session.roomId);
                }
                else if (n != 2) // kiểm tra đúng cú pháp 2 từ
                {
                    SendLine(c, "ERR SYNTAX Usage: CREATE_ROOM <room_name>");
                }
                else
                {
                    int newRoomId = CreateRoom(c, session.username, arg1); // tạo phòng & thêm chủ phòng vào phòng
                    SetSessionRoom(c, newRoomId);                          // cập nhật roomId cho phiên hiện tại

                    char msg[1280] = {0};
                    snprintf(msg, sizeof(msg), "OK ROOM_CREATED id=%d name=%s owner=%s", newRoomId, arg1, session.username);
                    SendLine(c, msg);
                    WriteLog("ROOM [socket=%d]: User '%s' created and joined room %d ('%s')", c, session.username, newRoomId, arg1);
                }
            }
            // 6. Lệnh LIST_ROOMS: liệt kê toàn bộ phòng hiện có
            else if (strcmp(cmd, "LIST_ROOMS") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban phai dang nhap de xem danh sach phong");
                    WriteLog("ROOM [socket=%d]: ListRooms denied (not logged in)", c);
                }
                else
                {
                    ListRooms(c);
                    WriteLog("ROOM [socket=%d]: User '%s' listed rooms", c, session.username);
                }
            }
            // 7. Lệnh JOIN_ROOM <room_id>: tham gia vào 1 phòng đấu giá
            else if (strcmp(cmd, "JOIN_ROOM") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban phai dang nhap truoc khi vao phong");
                    WriteLog("ROOM [socket=%d]: JoinRoom denied (not logged in)", c);
                }
                else if (session.roomId != -1) // mỗi người chỉ được ở tối đa 1 phòng tại 1 thời điểm
                {
                    char msg[256] = {0};
                    sprintf(msg, "ERR ALREADY_IN_ROOM Moi nguoi chi duoc tham gia 1 phong (hien tai: phong %d)", session.roomId);
                    SendLine(c, msg);
                    WriteLog("ROOM [socket=%d]: User '%s' JoinRoom denied (already in room %d)", c, session.username, session.roomId);
                }
                else if (n != 2 || atoi(arg1) <= 0) // kiểm tra room_id phải là số nguyên dương
                {
                    SendLine(c, "ERR SYNTAX Usage: JOIN_ROOM <room_id>");
                }
                else
                {
                    int roomId = atoi(arg1);
                    char roomName[128] = {0};
                    int res = JoinRoom(c, session.username, roomId, roomName);
                    if (res == 1)
                    {
                        SetSessionRoom(c, roomId); // ghi nhận client đang ở trong roomId
                        char msg[512] = {0};
                        sprintf(msg, "OK ROOM_JOINED id=%d name=%s", roomId, roomName);
                        SendLine(c, msg);
                        SendActiveItemInfo(c, roomId); // [Phase 4] gửi ngay vật phẩm đang đấu giá cho người mới vào phòng
                        WriteLog("ROOM [socket=%d]: User '%s' joined room %d ('%s')", c, session.username, roomId, roomName);
                    }
                    else if (res == 0)
                    {
                        SendLine(c, "ERR ROOM_NOT_FOUND Khong tim thay phong dau gia");
                        WriteLog("ROOM [socket=%d]: User '%s' failed to join room %d (not found)", c, session.username, roomId);
                    }
                    else
                    {
                        SendLine(c, "ERR ALREADY_IN_ROOM Ban da o trong phong nay roi");
                    }
                }
            }
            // 8. Lệnh LEAVE_ROOM: rời khỏi phòng hiện tại
            else if (strcmp(cmd, "LEAVE_ROOM") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
                else if (session.roomId == -1)
                {
                    SendLine(c, "ERR NOT_IN_ROOM Ban khong o trong phong dau gia nao");
                }
                else if (IsHighestBidder(session.roomId, session.username) == 1)
                {
                    // chặn chủ động rời phòng khi đang là người giữ giá cao nhất
                    SendLine(c, "ERR CANNOT_LEAVE Ban dang giu gia cao nhat, khong the roi phong luc nay");
                    WriteLog("ROOM [socket=%d]: User '%s' leave denied (highest bidder in room %d)", c, session.username, session.roomId);
                }
                else
                {
                    int oldRoomId = session.roomId;
                    LeaveRoom(c, session.username, oldRoomId); // xóa khỏi danh sách thành viên phòng
                    SetSessionRoom(c, -1);                     // reset trạng thái chưa ở phòng nào

                    char msg[256] = {0};
                    sprintf(msg, "OK ROOM_LEFT Da roi khoi phong %d", oldRoomId);
                    SendLine(c, msg);
                    WriteLog("ROOM [socket=%d]: User '%s' left room %d", c, session.username, oldRoomId);
                }
            }
            // 9. Lệnh ROOM_INFO: xem thông tin chi tiết phòng đang tham gia
            else if (strcmp(cmd, "ROOM_INFO") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
                else if (session.roomId == -1)
                {
                    SendLine(c, "ERR NOT_IN_ROOM Ban khong o trong phong dau gia nao");
                }
                else if (IsHighestBidder(session.roomId, session.username) == 1)
                {
                    // chặn chủ động rời phòng khi đang là người giữ giá cao nhất
                    SendLine(c, "ERR CANNOT_LEAVE Ban dang giu gia cao nhat, khong the roi phong luc nay");
                    WriteLog("ROOM [socket=%d]: User '%s' leave denied (highest bidder in room %d)", c, session.username, session.roomId);
                }
                else
                {
                    SendRoomInfo(c, session.roomId);
                }
            }
            // ==================== [PHASE 4: Vật phẩm, Tố giá & Mua ngay] ====================
            // 10. Lệnh ADD_ITEM <ten_sp> <gia_khoi_diem> <gia_ban_ngay>: chỉ chủ phòng được đăng bán
            else if (strcmp(cmd, "ADD_ITEM") == 0)
            {
                CLIENT_SESSION session;
                long long startPrice = 0;
                long long buyNowPrice = 0;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
                else if (session.roomId == -1)
                {
                    SendLine(c, "ERR NOT_IN_ROOM Ban phai o trong phong dau gia cua minh");
                }
                else if (IsRoomOwner(session.roomId, session.username) == 0)
                {
                    SendLine(c, "ERR PERMISSION_DENIED Chi chu phong moi duoc dang ban vat pham");
                    WriteLog("AUCTION [socket=%d]: User '%s' ADD_ITEM denied (not owner of room %d)", c, session.username, session.roomId);
                }
                else if (n != 4)
                {
                    SendLine(c, "ERR SYNTAX Usage: ADD_ITEM <name> <start_price> <buy_now_price>");
                }
                else if (ParseAmount(arg2, &startPrice) == 0 || ParseAmount(arg3, &buyNowPrice) == 0)
                {
                    // giá phải là số nguyên dương chỉ gồm chữ số, không quá MAX_PRICE
                    SendLine(c, "ERR INVALID_PRICE Gia phai la so nguyen duong, toi da 1000000000000");
                }
                else
                {
                    int activated = 0;
                    int itemId = AddItem(session.roomId, arg1, startPrice, buyNowPrice, &activated);
                    if (itemId > 0)
                    {
                        char msg[1280] = {0};
                        snprintf(msg, sizeof(msg), "OK ITEM_ADDED id=%d name=%s start=%lld buy_now=%lld status=%s",
                                 itemId, arg1, startPrice, buyNowPrice, activated ? "ACTIVE" : "PENDING");
                        SendLine(c, msg);
                        WriteLog("AUCTION [socket=%d]: Owner '%s' added item %d ('%s', start=%lld, buy_now=%lld) in room %d",
                                 c, session.username, itemId, arg1, startPrice, buyNowPrice, session.roomId);
                    }
                    else
                    {
                        SendLine(c, "ERR INVALID_PRICE Gia ban ngay phai lon hon gia khoi diem > 0");
                    }
                }
            }
            // 11. Lệnh DELETE_ITEM <item_id>: chủ phòng rút vật phẩm chưa đem ra đấu giá (PENDING)
            else if (strcmp(cmd, "DELETE_ITEM") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
                else if (session.roomId == -1)
                {
                    SendLine(c, "ERR NOT_IN_ROOM Ban khong o trong phong dau gia nao");
                }
                else if (IsHighestBidder(session.roomId, session.username) == 1)
                {
                    // chặn chủ động rời phòng khi đang là người giữ giá cao nhất
                    SendLine(c, "ERR CANNOT_LEAVE Ban dang giu gia cao nhat, khong the roi phong luc nay");
                    WriteLog("ROOM [socket=%d]: User '%s' leave denied (highest bidder in room %d)", c, session.username, session.roomId);
                }
                else if (IsRoomOwner(session.roomId, session.username) == 0)
                {
                    SendLine(c, "ERR PERMISSION_DENIED Chi chu phong moi duoc xoa vat pham");
                    WriteLog("AUCTION [socket=%d]: User '%s' DELETE_ITEM denied (not owner of room %d)", c, session.username, session.roomId);
                }
                else if (n != 2 || atoi(arg1) <= 0)
                {
                    SendLine(c, "ERR SYNTAX Usage: DELETE_ITEM <item_id>");
                }
                else
                {
                    int itemId = atoi(arg1);
                    int res = DeleteItem(session.roomId, itemId);
                    if (res == 1)
                    {
                        char msg[256] = {0};
                        snprintf(msg, sizeof(msg), "OK ITEM_DELETED id=%d", itemId);
                        SendLine(c, msg);
                        WriteLog("AUCTION [socket=%d]: Owner '%s' deleted pending item %d in room %d", c, session.username, itemId, session.roomId);
                    }
                    else if (res == 0)
                    {
                        SendLine(c, "ERR ITEM_NOT_FOUND Khong tim thay vat pham trong phong nay");
                    }
                    else
                    {
                        SendLine(c, "ERR ITEM_CANNOT_DELETE Chi duoc xoa vat pham chua dem ra dau gia");
                        WriteLog("AUCTION [socket=%d]: Owner '%s' failed to delete active/sold item %d", c, session.username, itemId);
                    }
                }
            }
            // 12. Lệnh LIST_ITEMS: liệt kê danh sách vật phẩm trong phòng hiện tại
            else if (strcmp(cmd, "LIST_ITEMS") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
                else if (session.roomId == -1)
                {
                    SendLine(c, "ERR NOT_IN_ROOM Ban khong o trong phong dau gia nao");
                }
                else if (IsHighestBidder(session.roomId, session.username) == 1)
                {
                    // chặn chủ động rời phòng khi đang là người giữ giá cao nhất
                    SendLine(c, "ERR CANNOT_LEAVE Ban dang giu gia cao nhat, khong the roi phong luc nay");
                    WriteLog("ROOM [socket=%d]: User '%s' leave denied (highest bidder in room %d)", c, session.username, session.roomId);
                }
                else
                {
                    ListItems(c, session.roomId);
                    WriteLog("AUCTION [socket=%d]: User '%s' listed items in room %d", c, session.username, session.roomId);
                }
            }
            // 13. Lệnh BID <so_tien>: tố giá vật phẩm đang đấu giá (lớn hơn giá hiện tại >= 10.000)
            else if (strcmp(cmd, "BID") == 0)
            {
                CLIENT_SESSION session;
                long long amount = 0;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
                else if (session.roomId == -1)
                {
                    SendLine(c, "ERR NOT_IN_ROOM Ban phai tham gia phong dau gia truoc khi to gia");
                }
                else if (IsRoomOwner(session.roomId, session.username) == 1)
                {
                    SendLine(c, "ERR OWNER_CANNOT_BID Chu phong khong duoc tu to gia vat pham cua minh");
                }
                else if (n != 2 || ParseAmount(arg1, &amount) == 0)
                {
                    SendLine(c, "ERR SYNTAX Usage: BID <amount> (so nguyen duong, toi da 1000000000000)");
                }
                else
                {
                    long long minRequired = 0;
                    long long buyNowPrice = 0;
                    int res = PlaceBid(session.roomId, session.username, amount, &minRequired, &buyNowPrice);
                    if (res == 1)
                    {
                        char msg[256] = {0};
                        snprintf(msg, sizeof(msg), "OK BID_ACCEPTED amount=%lld", amount);
                        SendLine(c, msg);
                        WriteLog("AUCTION [socket=%d]: User '%s' bid %lld in room %d", c, session.username, amount, session.roomId);
                    }
                    else if (res == -1)
                    {
                        SendLine(c, "ERR NO_ACTIVE_ITEM Hien khong co vat pham nao dang dau gia trong phong");
                    }
                    else if (res == -3)
                    {
                        char msg[256] = {0};
                        snprintf(msg, sizeof(msg), "ERR BID_EXCEEDS_BUY_NOW Gia dat phai < gia mua ngay %lld, hay dung BUY_NOW", buyNowPrice);
                        SendLine(c, msg);
                        WriteLog("AUCTION [socket=%d]: User '%s' bid %lld rejected (>= buy_now=%lld)", c, session.username, amount, buyNowPrice);
                    }
                    else
                    {
                        char msg[256] = {0};
                        snprintf(msg, sizeof(msg), "ERR BID_TOO_LOW Gia dat phai >= %lld (tang toi thieu 10000)", minRequired);
                        SendLine(c, msg);
                        WriteLog("AUCTION [socket=%d]: User '%s' bid %lld rejected (min=%lld)", c, session.username, amount, minRequired);
                    }
                }
            }
            // 14. Lệnh BUY_NOW: mua trực tiếp vật phẩm đang đấu giá không qua đấu giá
            else if (strcmp(cmd, "BUY_NOW") == 0)
            {
                CLIENT_SESSION session;
                if (GetSession(c, &session) == 0 || session.isLoggedIn == 0)
                {
                    SendLine(c, "ERR NOT_LOGGED_IN Ban chua dang nhap");
                }
                else if (session.roomId == -1)
                {
                    SendLine(c, "ERR NOT_IN_ROOM Ban phai tham gia phong dau gia truoc khi mua ngay");
                }
                else if (IsRoomOwner(session.roomId, session.username) == 1)
                {
                    SendLine(c, "ERR OWNER_CANNOT_BUY Chu phong khong duoc mua vat pham cua chinh minh");
                }
                else
                {
                    int res = BuyNow(session.roomId, session.username);
                    if (res == 1)
                    {
                        SendLine(c, "OK BUY_NOW_SUCCESS Ban da mua thanh cong vat pham");
                        WriteLog("AUCTION [socket=%d]: User '%s' bought active item directly in room %d", c, session.username, session.roomId);
                    }
                    else
                    {
                        SendLine(c, "ERR NO_ACTIVE_ITEM Hien khong co vat pham nao dang dau gia trong phong");
                    }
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

    // [Phase 3] tự động rời phòng nếu client ngắt kết nối đột ngột
    CLIENT_SESSION endSession;
    if (GetSession(c, &endSession) == 1 && endSession.isLoggedIn == 1 && endSession.roomId != -1)
    {
        LeaveRoom(c, endSession.username, endSession.roomId);
        WriteLog("ROOM [socket=%d]: User '%s' auto-left room %d due to disconnect", c, endSession.username, endSession.roomId);
    }

    WriteLog("DISCONNECT: Client %s:%d disconnected (socket=%d)", client.ip, client.port, c);
    // RemoveClient(c); // [Phase 1]
    RemoveSession(c); // [Phase 2]
    close(c);
    return NULL;
}

// int main() // [Phase 1-4]
int main(int argc, char **argv) // [Phase 5] hỗ trợ truyền ./server [bid_timeout_sec] [warn_interval_sec]
{
    int bidTimeout = DEFAULT_BID_TIMEOUT_SEC;
    int warnInterval = DEFAULT_WARN_INTERVAL_SEC;
    if (argc >= 2 && atoi(argv[1]) > 0)
        bidTimeout = atoi(argv[1]);
    if (argc >= 3 && atoi(argv[2]) > 0)
        warnInterval = atoi(argv[2]);

    // bỏ qua SIGPIPE: khi send() tới client vừa ngắt kết nối, send() chỉ trả về -1 (EPIPE)
    // thay vì kernel gửi SIGPIPE làm sập toàn bộ tiến trình server
    signal(SIGPIPE, SIG_IGN);

    // khởi tạo các module dùng chung của server
    InitLogger();
    // g_clientMutex = (pthread_mutex_t*)calloc(1, sizeof(pthread_mutex_t)); // [Phase 1]
    // pthread_mutex_init(g_clientMutex, NULL);                              // [Phase 1]
    InitAuth();                                  // [Phase 2] nạp tài khoản từ users.txt
    InitRooms();                                 // [Phase 3] khởi tạo danh sách phòng
    InitAuction();                               // [Phase 4] khởi tạo module vật phẩm & đấu giá
    StartAuctionTimer(bidTimeout, warnInterval); // [Phase 5] chạy luồng đếm ngược đấu giá

    // cấu hình địa chỉ server lắng nghe trên mọi IP ở cổng 5555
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
        listen(s, 32); // hàng đợi tối đa 32 kết nối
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
                pthread_create(&tid, NULL, ClientThread, arg); // tạo luồng phục vụ client này
                pthread_detach(tid);                           // tự động thu hồi tài nguyên luồng khi kết thúc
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
    CloseAuction(); // [Phase 4]
    CloseRooms();   // [Phase 3]
    CloseAuth();    // [Phase 2]
    CloseLogger();
    return 0;
}
