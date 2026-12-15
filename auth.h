#ifndef AUTH_H
#define AUTH_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

// cấu trúc lưu thông tin 1 tài khoản
typedef struct
{
    char username[128];
    char password[128];
} ACCOUNT;

// cấu trúc quản lý phiên làm việc (Session) gắn với mỗi socket client
typedef struct
{
    int sock;
    char ip[64];
    int port;
    int isLoggedIn;
    char username[128];
    int roomId; // -1 nếu chưa tham gia phòng đấu giá nào (dùng cho Giai đoạn 3)
} CLIENT_SESSION;

// khởi tạo module quản lý tài khoản & phiên (nạp danh sách tài khoản từ users.txt)
void InitAuth();

// giải phóng bộ nhớ và mutex của module auth
void CloseAuth();

// thêm phiên mới khi có client kết nối
void AddSession(int sock, const char* ip, int port);

// xóa phiên khi client ngắt kết nối (tự động giải phóng trạng thái đăng nhập)
void RemoveSession(int sock);

// lấy thông tin phiên hiện tại của socket (bản sao an toàn)
int GetSession(int sock, CLIENT_SESSION* outSession);

// cập nhật roomId cho phiên của socket (dùng cho Giai đoạn 3)
void SetSessionRoom(int sock, int roomId);

// đăng ký tài khoản mới:
// trả về: 1 (thành công), 0 (tài khoản đã tồn tại)
int RegisterAccount(const char* username, const char* password);

// đăng nhập vào phiên của socket c:
// trả về:
//   1: đăng nhập thành công
//  -1: phiên hiện tại đã đăng nhập rồi
//  -2: tài khoản không tồn tại
//  -3: sai mật khẩu
//  -4: tài khoản này đang được đăng nhập ở một client khác
int LoginSession(int sock, const char* username, const char* password);

// đăng xuất khỏi phiên của socket c:
// trả về: 1 (thành công), 0 (chưa đăng nhập)
int LogoutSession(int sock, char* outUsername);

#endif
