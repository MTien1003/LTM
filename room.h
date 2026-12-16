#ifndef ROOM_H
#define ROOM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

// cấu trúc lưu thông tin 1 phòng đấu giá
typedef struct
{
    int id;
    char name[128];
    char owner[128];    // username của chủ phòng
    int* members;       // danh sách socket của các client đang trong phòng
    int memberCount;    // số người hiện đang trong phòng
} AUCTION_ROOM;

// khởi tạo module quản lý phòng đấu giá
void InitRooms();

// giải phóng bộ nhớ và mutex của module phòng
void CloseRooms();

// tạo phòng đấu giá mới và tự động đưa chủ phòng (sock) vào phòng
// trả về: roomId (> 0) nếu thành công
int CreateRoom(int sock, const char* owner, const char* roomName);

// gửi danh sách tất cả các phòng đấu giá hiện có cho client sock
void ListRooms(int sock);

// cho client sock tham gia vào phòng roomId
// trả về: 1 (thành công), 0 (không tìm thấy phòng), -1 (đã có mặt trong phòng)
int JoinRoom(int sock, const char* username, int roomId, char* outRoomName);

// cho client sock rời khỏi phòng roomId
// trả về: 1 (thành công), 0 (không tìm thấy phòng hoặc không ở trong phòng)
int LeaveRoom(int sock, const char* username, int roomId);

// kiểm tra xem username có phải là chủ phòng của roomId không (dùng kiểm soát quyền)
// trả về: 1 (đúng là chủ phòng), 0 (không phải hoặc phòng không tồn tại)
int IsRoomOwner(int roomId, const char* username);

// gửi thông tin chi tiết của phòng roomId cho client sock
void SendRoomInfo(int sock, int roomId);

// gửi thông báo (broadcast) tới tất cả client đang ở trong phòng roomId
// nếu excludeSock >= 0 thì không gửi lại cho socket đó
void BroadcastRoom(int roomId, char* msg, int excludeSock);

#endif
