#ifndef AUCTION_H
#define AUCTION_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>

// trạng thái của một vật phẩm đấu giá
#define ITEM_PENDING  0   // đang chờ trong hàng đợi (chưa đấu giá -> chủ phòng có thể xóa)
#define ITEM_ACTIVE   1   // đang được đấu giá trong phòng
#define ITEM_SOLD     2   // đã bán (do mua ngay hoặc hết giờ có người thắng)
#define ITEM_EXPIRED  3   // hết giờ nhưng không có ai đặt giá

// bước giá tối thiểu mỗi lần tố giá: 10.000 đồng
#define MIN_BID_STEP              10000

// giá tối đa được phép (1.000.000.000.000 đồng): giữ mọi phép cộng giá (currentPrice + MIN_BID_STEP)
// nằm xa giới hạn của long long, tránh tràn số
#define MAX_PRICE                 1000000000000LL

// [Phase 5] cấu hình bộ đếm thời gian đấu giá (mặc định: 180 giây = 3 phút, cảnh báo 3 lần cách nhau 10 giây)
#define DEFAULT_BID_TIMEOUT_SEC   180
#define DEFAULT_WARN_INTERVAL_SEC 10
#define MAX_WARNINGS              3

// cấu trúc lưu thông tin 1 vật phẩm đấu giá
typedef struct
{
    int id;
    int roomId;                 // ID phòng chứa vật phẩm
    char name[128];             // tên vật phẩm
    long long startPrice;       // giá khởi điểm
    long long currentPrice;     // giá hiện tại
    long long buyNowPrice;      // giá bán ngay
    char highestBidder[128];    // người đang giữ giá cao nhất
    int hasBid;                 // 0: chưa ai đặt giá, 1: đã có người đặt giá
    int status;                 // ITEM_PENDING / ITEM_ACTIVE / ITEM_SOLD / ITEM_EXPIRED
    time_t lastBidTime;         // mốc thời gian lần đặt giá cuối (hoặc lúc bắt đầu phiên)
    time_t lastWarnTime;        // [Phase 5] mốc thời gian lần gửi cảnh báo gần nhất
    int warningCount;           // số lần đã gửi cảnh báo đếm ngược (0, 1, 2, 3)
} AUCTION_ITEM;

// khởi tạo module quản lý vật phẩm & đấu giá
void InitAuction();

// [Phase 5] khởi chạy luồng timer đếm ngược cho các phiên đấu giá
void StartAuctionTimer(int bidTimeoutSec, int warnIntervalSec);

// giải phóng bộ nhớ và mutex của module đấu giá
void CloseAuction();

// thêm vật phẩm mới vào phòng roomId (nếu phòng chưa có vật phẩm đang đấu giá thì tự động bắt đầu ngay)
// trả về: itemId (> 0) nếu thành công, -1 nếu giá không hợp lệ
int AddItem(int roomId, const char* name, long long startPrice, long long buyNowPrice, int* outActivated);

// xóa vật phẩm itemId trong phòng roomId (chỉ xóa được khi status == ITEM_PENDING)
// trả về: 1 (xóa thành công), 0 (không tìm thấy), -1 (vật phẩm đang đấu giá hoặc đã kết thúc, không được xóa)
int DeleteItem(int roomId, int itemId);

// gửi danh sách tất cả vật phẩm trong phòng roomId cho client sock
void ListItems(int sock, int roomId);

// gửi thông tin vật phẩm đang đấu giá hiện tại của phòng roomId cho client sock (dùng khi mới JOIN_ROOM)
void SendActiveItemInfo(int sock, int roomId);

// xử lý lệnh tố giá BID <amount> của username trong phòng roomId
// trả về:
//   1: đặt giá hợp lệ
//  -1: phòng hiện không có vật phẩm nào đang đấu giá
//  -2: giá đặt không đủ (phải >= giá hiện tại + 10.000)
//  -3: giá đặt >= giá mua ngay (phải dùng BUY_NOW)
int PlaceBid(int roomId, const char* username, long long amount, long long* outMinRequired, long long* outBuyNowPrice);

// đọc số tiền từ chuỗi: chỉ chấp nhận số nguyên dương viết toàn chữ số, không vượt MAX_PRICE
// trả về: 1 (hợp lệ, ghi vào outValue), 0 (không hợp lệ: chứa ký tự lạ, <= 0, quá lớn)
int ParseAmount(const char* text, long long* outValue);

// xử lý lệnh mua ngay BUY_NOW của username trong phòng roomId
// trả về: 1 (mua ngay thành công), -1 (không có vật phẩm nào đang đấu giá)
int BuyNow(int roomId, const char* username);

// kiểm tra xem username có đang là người giữ giá cao nhất của vật phẩm đang ACTIVE trong phòng không
// trả về: 1 (đúng), 0 (không phải hoặc phòng không có vật phẩm đang đấu giá)
int IsHighestBidder(int roomId, const char* username);

#endif
