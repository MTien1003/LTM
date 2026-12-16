// Module 3: Quản lý Phòng đấu giá & Kiểm soát quyền truy cập
#include "room.h"
#include "net_utils.h"
#include "logger.h"

AUCTION_ROOM* g_rooms = NULL;       // mảng động lưu danh sách các phòng đấu giá
int g_roomCount = 0;                // tổng số phòng hiện có
int g_nextRoomId = 1;               // ID tự tăng cho mỗi phòng mới tạo

pthread_mutex_t* g_roomMutex = NULL; // mutex đồng bộ khi nhiều luồng cùng thao tác trên danh sách phòng

// khởi tạo mutex và reset danh sách phòng khi server bật
void InitRooms()
{
    if (g_roomMutex == NULL)
    {
        g_roomMutex = (pthread_mutex_t*)calloc(1, sizeof(pthread_mutex_t));
        pthread_mutex_init(g_roomMutex, NULL);
    }
    g_rooms = NULL;
    g_roomCount = 0;
    g_nextRoomId = 1;
    WriteLog("ROOM: Room Manager initialized");
}

// giải phóng bộ nhớ danh sách thành viên, danh sách phòng và hủy mutex khi tắt server
void CloseRooms()
{
    if (g_roomMutex != NULL)
    {
        pthread_mutex_lock(g_roomMutex);
        // giải phóng mảng members của từng phòng trước
        for (int i = 0; i < g_roomCount; i++)
        {
            if (g_rooms[i].members != NULL)
            {
                free(g_rooms[i].members);
                g_rooms[i].members = NULL;
            }
        }
        // giải phóng mảng các phòng
        if (g_rooms != NULL)
        {
            free(g_rooms);
            g_rooms = NULL;
        }
        g_roomCount = 0;
        pthread_mutex_unlock(g_roomMutex);

        pthread_mutex_destroy(g_roomMutex);
        free(g_roomMutex);
        g_roomMutex = NULL;
    }
}

// tạo phòng mới, gán chủ phòng và tự động thêm chủ phòng vào danh sách thành viên
int CreateRoom(int sock, const char* owner, const char* roomName)
{
    pthread_mutex_lock(g_roomMutex);

    // mở rộng mảng động thêm 1 phòng mới
    g_rooms = (AUCTION_ROOM*)realloc(g_rooms, (g_roomCount + 1) * sizeof(AUCTION_ROOM));
    AUCTION_ROOM* room = &g_rooms[g_roomCount];
    memset(room, 0, sizeof(AUCTION_ROOM));

    room->id = g_nextRoomId++;
    strncpy(room->name, roomName, sizeof(room->name) - 1);
    strncpy(room->owner, owner, sizeof(room->owner) - 1);

    // thêm socket chủ phòng làm thành viên đầu tiên
    room->members = (int*)calloc(1, sizeof(int));
    room->members[0] = sock;
    room->memberCount = 1;

    int newRoomId = room->id;
    g_roomCount++;

    pthread_mutex_unlock(g_roomMutex);
    return newRoomId; // trả về ID của phòng vừa tạo
}

// gửi danh sách tất cả các phòng hiện có về cho client yêu cầu
void ListRooms(int sock)
{
    pthread_mutex_lock(g_roomMutex);

    // gửi dòng tiêu đề kèm tổng số phòng
    char header[256] = { 0 };
    sprintf(header, "OK ROOM_LIST %d", g_roomCount);
    SendLine(sock, header);

    // lần lượt gửi thông tin từng phòng
    for (int i = 0; i < g_roomCount; i++)
    {
        char line[512] = { 0 };
        sprintf(line, "ROOM id=%d name=%s owner=%s members=%d",
                g_rooms[i].id, g_rooms[i].name, g_rooms[i].owner, g_rooms[i].memberCount);
        SendLine(sock, line);
    }

    // đánh dấu kết thúc danh sách để client dừng đọc
    SendLine(sock, "END_LIST");

    pthread_mutex_unlock(g_roomMutex);
}

// thêm client vào phòng theo roomId và báo cho các thành viên khác biết
// trả về: 1 (thành công), 0 (không thấy phòng), -1 (đã ở trong phòng)
int JoinRoom(int sock, const char* username, int roomId, char* outRoomName)
{
    pthread_mutex_lock(g_roomMutex);

    // tìm vị trí phòng theo roomId
    int idx = -1;
    for (int i = 0; i < g_roomCount; i++)
    {
        if (g_rooms[i].id == roomId)
        {
            idx = i;
            break;
        }
    }

    if (idx == -1)
    {
        pthread_mutex_unlock(g_roomMutex);
        return 0; // không tìm thấy phòng
    }

    AUCTION_ROOM* room = &g_rooms[idx];

    // kiểm tra tránh thêm trùng socket vào cùng 1 phòng
    for (int i = 0; i < room->memberCount; i++)
    {
        if (room->members[i] == sock)
        {
            pthread_mutex_unlock(g_roomMutex);
            return -1;
        }
    }

    // mở rộng mảng members và thêm socket mới vào cuối
    room->members = (int*)realloc(room->members, (room->memberCount + 1) * sizeof(int));
    room->members[room->memberCount++] = sock;

    // trả tên phòng ra ngoài để server phản hồi cho client
    if (outRoomName != NULL)
    {
        strcpy(outRoomName, room->name);
    }

    // gửi thông báo realtime cho các thành viên khác đang trong phòng
    char notifyMsg[512] = { 0 };
    sprintf(notifyMsg, "NOTIFY [Room %d] %s da tham gia phong (members=%d)",
            room->id, username, room->memberCount);
    for (int i = 0; i < room->memberCount; i++)
    {
        if (room->members[i] != sock)
        {
            SendLine(room->members[i], notifyMsg);
        }
    }

    pthread_mutex_unlock(g_roomMutex);
    return 1;
}

// xóa client khỏi phòng hiện tại và báo cho các thành viên còn lại
int LeaveRoom(int sock, const char* username, int roomId)
{
    pthread_mutex_lock(g_roomMutex);

    // tìm phòng theo roomId
    int idx = -1;
    for (int i = 0; i < g_roomCount; i++)
    {
        if (g_rooms[i].id == roomId)
        {
            idx = i;
            break;
        }
    }

    if (idx == -1)
    {
        pthread_mutex_unlock(g_roomMutex);
        return 0;
    }

    AUCTION_ROOM* room = &g_rooms[idx];
    int found = 0;
    // tìm socket trong mảng members rồi dồn các phần tử phía sau lên để xóa
    for (int i = 0; i < room->memberCount; i++)
    {
        if (room->members[i] == sock)
        {
            for (int j = i; j < room->memberCount - 1; j++)
            {
                room->members[j] = room->members[j + 1];
            }
            room->memberCount--;
            found = 1;
            break;
        }
    }

    // nếu xóa thành công -> báo cho những người còn lại trong phòng
    if (found == 1)
    {
        char notifyMsg[512] = { 0 };
        sprintf(notifyMsg, "NOTIFY [Room %d] %s da roi phong (members=%d)",
                room->id, username, room->memberCount);
        for (int i = 0; i < room->memberCount; i++)
        {
            SendLine(room->members[i], notifyMsg);
        }
    }

    pthread_mutex_unlock(g_roomMutex);
    return found;
}

// kiểm tra username có phải chủ phòng của roomId không (dùng để phân quyền thêm/xóa vật phẩm)
int IsRoomOwner(int roomId, const char* username)
{
    int isOwner = 0;
    pthread_mutex_lock(g_roomMutex);
    for (int i = 0; i < g_roomCount; i++)
    {
        if (g_rooms[i].id == roomId)
        {
            if (strcmp(g_rooms[i].owner, username) == 0)
            {
                isOwner = 1;
            }
            break;
        }
    }
    pthread_mutex_unlock(g_roomMutex);
    return isOwner;
}

// gửi thông tin chi tiết của 1 phòng (id, tên, chủ phòng, số người) cho client
void SendRoomInfo(int sock, int roomId)
{
    pthread_mutex_lock(g_roomMutex);
    int found = 0;
    for (int i = 0; i < g_roomCount; i++)
    {
        if (g_rooms[i].id == roomId)
        {
            char msg[512] = { 0 };
            sprintf(msg, "OK ROOM_INFO id=%d name=%s owner=%s members=%d",
                    g_rooms[i].id, g_rooms[i].name, g_rooms[i].owner, g_rooms[i].memberCount);
            SendLine(sock, msg);
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(g_roomMutex);

    if (found == 0)
    {
        SendLine(sock, "ERR ROOM_NOT_FOUND Phong khong ton tai");
    }
}

// gửi 1 thông điệp tới tất cả thành viên trong phòng (bỏ qua excludeSock nếu >= 0)
void BroadcastRoom(int roomId, char* msg, int excludeSock)
{
    pthread_mutex_lock(g_roomMutex);
    for (int i = 0; i < g_roomCount; i++)
    {
        if (g_rooms[i].id == roomId)
        {
            for (int j = 0; j < g_rooms[i].memberCount; j++)
            {
                if (g_rooms[i].members[j] != excludeSock)
                {
                    SendLine(g_rooms[i].members[j], msg);
                }
            }
            break;
        }
    }
    pthread_mutex_unlock(g_roomMutex);
}
