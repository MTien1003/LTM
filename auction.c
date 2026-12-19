// Module 4 & 5: Quản lý Vật phẩm, Tố giá (BID), Mua trực tiếp (BUY_NOW) & Bộ đếm thời gian (Timer)
#include "auction.h"
#include <errno.h>
#include "room.h"
#include "net_utils.h"
#include "logger.h"

AUCTION_ITEM* g_items = NULL;           // mảng động lưu tất cả vật phẩm của các phòng
int g_itemCount = 0;                    // tổng số vật phẩm hiện có
int g_nextItemId = 1;                   // ID tự tăng cho mỗi vật phẩm mới

pthread_mutex_t* g_auctionMutex = NULL; // mutex đồng bộ khi nhiều luồng thao tác lên vật phẩm

// [Phase 5] biến điều khiển luồng Timer đếm ngược
int g_bidTimeoutSec = DEFAULT_BID_TIMEOUT_SEC;     // thời gian chờ sau mỗi lần đặt giá (mặc định 180s = 3 phút)
int g_warnIntervalSec = DEFAULT_WARN_INTERVAL_SEC; // khoảng cách giữa 3 lần cảnh báo (mặc định 10s)
int g_timerRunning = 0;
pthread_t g_timerTid = 0;

// cấu trúc tạm dùng để gom các thông báo cần broadcast ra ngoài mutex (tránh deadlock)
typedef struct
{
    int roomId;
    char msg[512];
} TIMER_NOTIFY;

// chuyển mã trạng thái sang chuỗi dễ đọc
const char* StatusToString(int status)
{
    if (status == ITEM_PENDING) return "PENDING";
    if (status == ITEM_ACTIVE)  return "ACTIVE";
    if (status == ITEM_SOLD)    return "SOLD";
    return "EXPIRED";
}

// khởi tạo mutex và reset danh sách vật phẩm
void InitAuction()
{
    if (g_auctionMutex == NULL)
    {
        g_auctionMutex = (pthread_mutex_t*)calloc(1, sizeof(pthread_mutex_t));
        pthread_mutex_init(g_auctionMutex, NULL);
    }
    g_items = NULL;
    g_itemCount = 0;
    g_nextItemId = 1;
    WriteLog("AUCTION: Auction Engine initialized");
}

// giải phóng mảng vật phẩm, dừng luồng timer và hủy mutex khi tắt server
void CloseAuction()
{
    // [Phase 5] dừng luồng timer nếu đang chạy
    if (g_timerRunning == 1)
    {
        g_timerRunning = 0;
        pthread_join(g_timerTid, NULL);
    }

    if (g_auctionMutex != NULL)
    {
        pthread_mutex_lock(g_auctionMutex);
        if (g_items != NULL)
        {
            free(g_items);
            g_items = NULL;
        }
        g_itemCount = 0;
        pthread_mutex_unlock(g_auctionMutex);

        pthread_mutex_destroy(g_auctionMutex);
        free(g_auctionMutex);
        g_auctionMutex = NULL;
    }
}

// hàm nội bộ (gọi khi ĐÃ giữ g_auctionMutex): tìm chỉ số vật phẩm đang ACTIVE trong roomId
int FindActiveItemIndexLocked(int roomId)
{
    for (int i = 0; i < g_itemCount; i++)
    {
        if (g_items[i].roomId == roomId && g_items[i].status == ITEM_ACTIVE)
        {
            return i;
        }
    }
    return -1;
}

// hàm nội bộ (gọi khi ĐÃ giữ g_auctionMutex): kích hoạt vật phẩm PENDING đầu tiên của roomId
// trả về 1 nếu có vật phẩm mới được đưa lên đấu giá và copy thông tin ra outItem
int ActivateNextItemLocked(int roomId, AUCTION_ITEM* outItem)
{
    if (FindActiveItemIndexLocked(roomId) != -1)
    {
        return 0; // phòng đang có vật phẩm đấu giá rồi
    }

    for (int i = 0; i < g_itemCount; i++)
    {
        if (g_items[i].roomId == roomId && g_items[i].status == ITEM_PENDING)
        {
            g_items[i].status = ITEM_ACTIVE;
            g_items[i].lastBidTime = time(NULL);
            g_items[i].lastWarnTime = 0;
            g_items[i].warningCount = 0;
            if (outItem != NULL)
            {
                *outItem = g_items[i];
            }
            return 1;
        }
    }
    return 0;
}

// thêm vật phẩm mới vào phòng; nếu phòng đang rảnh thì tự động đưa lên đấu giá ngay
int AddItem(int roomId, const char* name, long long startPrice, long long buyNowPrice, int* outActivated)
{
    // kiểm tra giá hợp lệ: giá bán ngay phải lớn hơn giá khởi điểm > 0
    if (startPrice <= 0 || buyNowPrice <= startPrice || buyNowPrice > MAX_PRICE)
    {
        return -1;
    }

    int activated = 0;
    AUCTION_ITEM activatedItem;
    memset(&activatedItem, 0, sizeof(AUCTION_ITEM));

    pthread_mutex_lock(g_auctionMutex);

    // mở rộng mảng động thêm 1 vật phẩm mới
    g_items = (AUCTION_ITEM*)realloc(g_items, (g_itemCount + 1) * sizeof(AUCTION_ITEM));
    AUCTION_ITEM* item = &g_items[g_itemCount];
    memset(item, 0, sizeof(AUCTION_ITEM));

    item->id = g_nextItemId++;
    item->roomId = roomId;
    strncpy(item->name, name, sizeof(item->name) - 1);
    item->startPrice = startPrice;
    item->currentPrice = startPrice;
    item->buyNowPrice = buyNowPrice;
    item->hasBid = 0;
    item->status = ITEM_PENDING;
    item->lastBidTime = 0;
    item->warningCount = 0;

    int newItemId = item->id;
    g_itemCount++;

    // nếu phòng chưa có vật phẩm nào đang đấu giá -> đưa ngay vật phẩm này lên sàn
    activated = ActivateNextItemLocked(roomId, &activatedItem);

    pthread_mutex_unlock(g_auctionMutex);

    if (outActivated != NULL)
    {
        *outActivated = activated;
    }

    // gửi thông báo broadcast (gọi NGOÀI g_auctionMutex để tránh deadlock với g_roomMutex)
    if (activated == 1)
    {
        char msg[512] = { 0 };
        snprintf(msg, sizeof(msg),
                 "BROADCAST [Room %d] BAT DAU DAU GIA vat pham id=%d name=%s start=%lld buy_now=%lld",
                 roomId, activatedItem.id, activatedItem.name, activatedItem.startPrice, activatedItem.buyNowPrice);
        BroadcastRoom(roomId, msg, -1);
        WriteLog("AUCTION [Room %d]: Started auction for item %d ('%s')", roomId, activatedItem.id, activatedItem.name);
    }

    return newItemId;
}

// xóa vật phẩm khỏi phòng (chỉ cho phép khi vật phẩm đang ở trạng thái PENDING)
int DeleteItem(int roomId, int itemId)
{
    pthread_mutex_lock(g_auctionMutex);

    int idx = -1;
    for (int i = 0; i < g_itemCount; i++)
    {
        if (g_items[i].roomId == roomId && g_items[i].id == itemId)
        {
            idx = i;
            break;
        }
    }

    if (idx == -1)
    {
        pthread_mutex_unlock(g_auctionMutex);
        return 0; // không tìm thấy vật phẩm trong phòng này
    }

    // nếu vật phẩm đang đấu giá hoặc đã bán -> không được phép rút/xóa
    if (g_items[idx].status != ITEM_PENDING)
    {
        pthread_mutex_unlock(g_auctionMutex);
        return -1;
    }

    // dồn các phần tử phía sau lên để xóa vật phẩm khỏi mảng
    for (int j = idx; j < g_itemCount - 1; j++)
    {
        g_items[j] = g_items[j + 1];
    }
    g_itemCount--;

    pthread_mutex_unlock(g_auctionMutex);
    return 1;
}

// gửi danh sách toàn bộ vật phẩm trong phòng roomId cho client
void ListItems(int sock, int roomId)
{
    pthread_mutex_lock(g_auctionMutex);

    // đếm số vật phẩm thuộc phòng roomId
    int count = 0;
    for (int i = 0; i < g_itemCount; i++)
    {
        if (g_items[i].roomId == roomId)
        {
            count++;
        }
    }

    char header[256] = { 0 };
    snprintf(header, sizeof(header), "OK ITEM_LIST %d", count);
    SendLine(sock, header);

    for (int i = 0; i < g_itemCount; i++)
    {
        if (g_items[i].roomId == roomId)
        {
            char line[512] = { 0 };
            const char* leader = g_items[i].hasBid ? g_items[i].highestBidder : "none";
            snprintf(line, sizeof(line),
                     "ITEM id=%d name=%s start=%lld current=%lld buy_now=%lld leader=%s status=%s",
                     g_items[i].id, g_items[i].name, g_items[i].startPrice,
                     g_items[i].currentPrice, g_items[i].buyNowPrice,
                     leader, StatusToString(g_items[i].status));
            SendLine(sock, line);
        }
    }

    SendLine(sock, "END_LIST");

    pthread_mutex_unlock(g_auctionMutex);
}

// gửi thông tin vật phẩm đang đấu giá hiện tại cho người mới vào phòng
void SendActiveItemInfo(int sock, int roomId)
{
    AUCTION_ITEM activeItem;
    int hasActive = 0;

    pthread_mutex_lock(g_auctionMutex);
    int idx = FindActiveItemIndexLocked(roomId);
    if (idx != -1)
    {
        activeItem = g_items[idx];
        hasActive = 1;
    }
    pthread_mutex_unlock(g_auctionMutex);

    if (hasActive == 1)
    {
        char msg[512] = { 0 };
        const char* leader = activeItem.hasBid ? activeItem.highestBidder : "none";
        snprintf(msg, sizeof(msg),
                 "NOTIFY [Room %d] Vat pham dang dau gia: id=%d name=%s current=%lld buy_now=%lld leader=%s",
                 roomId, activeItem.id, activeItem.name,
                 activeItem.currentPrice, activeItem.buyNowPrice, leader);
        SendLine(sock, msg);
    }
}

// xử lý lệnh tố giá BID <amount>
int PlaceBid(int roomId, const char* username, long long amount, long long* outMinRequired, long long* outBuyNowPrice)
{
    AUCTION_ITEM updatedItem;
    memset(&updatedItem, 0, sizeof(AUCTION_ITEM));

    pthread_mutex_lock(g_auctionMutex);

    int idx = FindActiveItemIndexLocked(roomId);
    if (idx == -1)
    {
        pthread_mutex_unlock(g_auctionMutex);
        return -1; // không có vật phẩm nào đang đấu giá
    }

    AUCTION_ITEM* item = &g_items[idx];
    long long minRequired = item->currentPrice + MIN_BID_STEP;
    if (outMinRequired != NULL)
    {
        *outMinRequired = minRequired;
    }
    if (outBuyNowPrice != NULL)
    {
        *outBuyNowPrice = item->buyNowPrice;
    }

    // kiểm tra luật tố giá: phải lớn hơn giá hiện tại ít nhất 10.000 đồng
    if (amount < minRequired)
    {
        pthread_mutex_unlock(g_auctionMutex);
        return -2;
    }

    // giá đấu không được chạm/vượt giá mua ngay: muốn trả mức đó thì phải dùng BUY_NOW
    if (amount >= item->buyNowPrice)
    {
        pthread_mutex_unlock(g_auctionMutex);
        return -3;
    }

    // cập nhật giá mới, người giữ giá cao nhất và reset đồng hồ đếm ngược
    item->currentPrice = amount;
    strncpy(item->highestBidder, username, sizeof(item->highestBidder) - 1);
    item->hasBid = 1;
    item->lastBidTime = time(NULL);
    item->lastWarnTime = 0; // [Phase 5] reset mốc cảnh báo khi có người trả giá cao hơn
    item->warningCount = 0;

    updatedItem = *item;

    pthread_mutex_unlock(g_auctionMutex);

    // thông báo giá mới cho toàn bộ người dùng trong phòng
    char msg[512] = { 0 };
    snprintf(msg, sizeof(msg),
             "BROADCAST [Room %d] %s dat gia %lld cho vat pham '%s' (id=%d)",
             roomId, username, updatedItem.currentPrice, updatedItem.name, updatedItem.id);
    BroadcastRoom(roomId, msg, -1);

    return 1;
}

// xử lý lệnh mua trực tiếp BUY_NOW
int BuyNow(int roomId, const char* username)
{
    AUCTION_ITEM soldItem;
    AUCTION_ITEM nextItem;
    int hasNext = 0;

    pthread_mutex_lock(g_auctionMutex);

    int idx = FindActiveItemIndexLocked(roomId);
    if (idx == -1)
    {
        pthread_mutex_unlock(g_auctionMutex);
        return -1; // không có vật phẩm nào đang đấu giá
    }

    // chốt ngay vật phẩm ở mức giá bán ngay
    AUCTION_ITEM* item = &g_items[idx];
    item->currentPrice = item->buyNowPrice;
    strncpy(item->highestBidder, username, sizeof(item->highestBidder) - 1);
    item->hasBid = 1;
    item->status = ITEM_SOLD;
    soldItem = *item;

    // tự động đưa vật phẩm tiếp theo trong hàng đợi lên đấu giá (nếu có)
    hasNext = ActivateNextItemLocked(roomId, &nextItem);

    pthread_mutex_unlock(g_auctionMutex);

    // thông báo kết quả mua ngay cho toàn phòng
    char soldMsg[512] = { 0 };
    snprintf(soldMsg, sizeof(soldMsg),
             "BROADCAST [Room %d] %s da MUA NGAY vat pham '%s' (id=%d) voi gia %lld! Phien ket thuc.",
             roomId, username, soldItem.name, soldItem.id, soldItem.buyNowPrice);
    BroadcastRoom(roomId, soldMsg, -1);

    // nếu còn vật phẩm kế tiếp -> thông báo bắt đầu phiên đấu giá mới
    if (hasNext == 1)
    {
        char nextMsg[512] = { 0 };
        snprintf(nextMsg, sizeof(nextMsg),
                 "BROADCAST [Room %d] BAT DAU DAU GIA vat pham tiep theo: id=%d name=%s start=%lld buy_now=%lld",
                 roomId, nextItem.id, nextItem.name, nextItem.startPrice, nextItem.buyNowPrice);
        BroadcastRoom(roomId, nextMsg, -1);
        WriteLog("AUCTION [Room %d]: Auto-started next item %d ('%s')", roomId, nextItem.id, nextItem.name);
    }

    return 1;
}

// kiểm tra username có đang giữ giá cao nhất của vật phẩm đang ACTIVE trong roomId không
int IsHighestBidder(int roomId, const char* username)
{
    int result = 0;
    pthread_mutex_lock(g_auctionMutex);
    int idx = FindActiveItemIndexLocked(roomId);
    if (idx != -1 && g_items[idx].hasBid == 1 && strcmp(g_items[idx].highestBidder, username) == 0)
    {
        result = 1;
    }
    pthread_mutex_unlock(g_auctionMutex);
    return result;
}

// ==================== [PHASE 5: Luồng Timer đếm ngược & Cảnh báo 3 lần] ====================
void* AuctionTimerThread(void* arg)
{
    (void)arg;
    WriteLog("TIMER: Auction timer started (bid_timeout=%ds, warn_interval=%ds)", g_bidTimeoutSec, g_warnIntervalSec);

    while (g_timerRunning == 1)
    {
        sleep(1); // quét định kỳ mỗi 1 giây

        TIMER_NOTIFY notifies[64];
        int notifyCount = 0;
        time_t now = time(NULL);

        pthread_mutex_lock(g_auctionMutex);

        for (int i = 0; i < g_itemCount; i++)
        {
            AUCTION_ITEM* item = &g_items[i];
            if (item->status != ITEM_ACTIVE)
            {
                continue;
            }

            // 1. Đã quá thời gian chờ sau lần đặt giá cuối -> phát cảnh báo lần 1
            if (item->warningCount == 0 && (now - item->lastBidTime) >= g_bidTimeoutSec)
            {
                item->warningCount = 1;
                item->lastWarnTime = now;
                if (notifyCount < 64)
                {
                    const char* leader = item->hasBid ? item->highestBidder : "chua_co";
                    notifies[notifyCount].roomId = item->roomId;
                    snprintf(notifies[notifyCount].msg, sizeof(notifies[notifyCount].msg),
                             "BROADCAST [Room %d] CANH BAO LAN 1: Vat pham '%s' (id=%d) gia hien tai %lld (leader=%s)!",
                             item->roomId, item->name, item->id, item->currentPrice, leader);
                    notifyCount++;
                }
            }
            // 2. Đang ở cảnh báo lần 1 hoặc 2 và đủ khoảng cách thời gian -> phát cảnh báo tiếp theo (lần 2, lần 3)
            else if (item->warningCount > 0 && item->warningCount < MAX_WARNINGS &&
                     (now - item->lastWarnTime) >= g_warnIntervalSec)
            {
                item->warningCount++;
                item->lastWarnTime = now;
                if (notifyCount < 64)
                {
                    const char* leader = item->hasBid ? item->highestBidder : "chua_co";
                    notifies[notifyCount].roomId = item->roomId;
                    snprintf(notifies[notifyCount].msg, sizeof(notifies[notifyCount].msg),
                             "BROADCAST [Room %d] CANH BAO LAN %d: Vat pham '%s' (id=%d) gia hien tai %lld (leader=%s)!",
                             item->roomId, item->warningCount, item->name, item->id, item->currentPrice, leader);
                    notifyCount++;
                }
            }
            // 3. Đã qua đủ 3 lần cảnh báo mà không có ai trả giá cao hơn -> chốt phiên & chuyển vật phẩm kế tiếp
            else if (item->warningCount >= MAX_WARNINGS && (now - item->lastWarnTime) >= g_warnIntervalSec)
            {
                if (item->hasBid == 1)
                {
                    item->status = ITEM_SOLD;
                    if (notifyCount < 64)
                    {
                        notifies[notifyCount].roomId = item->roomId;
                        snprintf(notifies[notifyCount].msg, sizeof(notifies[notifyCount].msg),
                                 "BROADCAST [Room %d] CHOT PHIEN! %s CHIEN THANG vat pham '%s' (id=%d) voi gia %lld!",
                                 item->roomId, item->highestBidder, item->name, item->id, item->currentPrice);
                        notifyCount++;
                    }
                    WriteLog("AUCTION [Room %d]: Item %d ('%s') SOLD to '%s' for %lld (timeout)",
                             item->roomId, item->id, item->name, item->highestBidder, item->currentPrice);
                }
                else
                {
                    item->status = ITEM_EXPIRED;
                    if (notifyCount < 64)
                    {
                        notifies[notifyCount].roomId = item->roomId;
                        snprintf(notifies[notifyCount].msg, sizeof(notifies[notifyCount].msg),
                                 "BROADCAST [Room %d] HET GIO! Khong co ai dat gia cho vat pham '%s' (id=%d).",
                                 item->roomId, item->name, item->id);
                        notifyCount++;
                    }
                    WriteLog("AUCTION [Room %d]: Item %d ('%s') EXPIRED (no bids)", item->roomId, item->id, item->name);
                }

                // tự động kích hoạt vật phẩm PENDING kế tiếp trong phòng (nếu có)
                AUCTION_ITEM nextItem;
                if (ActivateNextItemLocked(item->roomId, &nextItem) == 1 && notifyCount < 64)
                {
                    notifies[notifyCount].roomId = item->roomId;
                    snprintf(notifies[notifyCount].msg, sizeof(notifies[notifyCount].msg),
                             "BROADCAST [Room %d] BAT DAU DAU GIA vat pham tiep theo: id=%d name=%s start=%lld buy_now=%lld",
                             item->roomId, nextItem.id, nextItem.name, nextItem.startPrice, nextItem.buyNowPrice);
                    notifyCount++;
                    WriteLog("AUCTION [Room %d]: Auto-started next item %d ('%s')", item->roomId, nextItem.id, nextItem.name);
                }
            }
        }

        pthread_mutex_unlock(g_auctionMutex);

        // gửi toàn bộ thông báo ra ngoài lock g_auctionMutex để tuyệt đối tránh deadlock
        for (int i = 0; i < notifyCount; i++)
        {
            BroadcastRoom(notifies[i].roomId, notifies[i].msg, -1);
            WriteLog("TIMER_BROADCAST: %s", notifies[i].msg);
        }
    }

    return NULL;
}

void StartAuctionTimer(int bidTimeoutSec, int warnIntervalSec)
{
    if (bidTimeoutSec > 0) g_bidTimeoutSec = bidTimeoutSec;
    if (warnIntervalSec > 0) g_warnIntervalSec = warnIntervalSec;

    if (g_timerRunning == 0)
    {
        g_timerRunning = 1;
        pthread_create(&g_timerTid, NULL, AuctionTimerThread, NULL);
    }
}

// đọc số tiền từ chuỗi bằng strtoll, kiểm tra endptr và errno thay cho atoll
// (atoll chấp nhận "12abc" thành 12 và ép số quá lớn về LLONG_MAX)
int ParseAmount(const char* text, long long* outValue)
{
    if (text == NULL || text[0] < '0' || text[0] > '9')
    {
        return 0; // rỗng, có dấu +/-, khoảng trắng hoặc ký tự lạ ở đầu
    }

    char* end = NULL;
    errno = 0;
    long long value = strtoll(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0')
    {
        return 0; // tràn số hoặc còn ký tự thừa phía sau (vd: "12abc")
    }
    if (value <= 0 || value > MAX_PRICE)
    {
        return 0;
    }

    *outValue = value;
    return 1;
}
