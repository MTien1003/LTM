// Module 1: Xử lý truyền dòng (TCP Stream Framing)
#include "net_utils.h"

// dùng để gửi đủ số byte dữ liệu qua socket TCP 
int Send(int c, char* data, int len)
{
    int sent = 0;
    while (sent < len)
    {
        int tmp = send(c, data + sent, len - sent, 0);
        if (tmp <= 0)
        {
            return 0;
        }else
            sent += tmp;
    }
    return 1;
}

// gửi 1 dòng văn bản kết thúc bằng '\n'
int SendLine(int c, char* msg)
{
    int len = strlen(msg);
    if (len > 0 && msg[len - 1] == '\n')
    {
        return Send(c, msg, len);
    }else
    {
        char buffer[2048] = { 0 };
        sprintf(buffer, "%s\n", msg);
        return Send(c, buffer, strlen(buffer));
    }
}

// nhận chính xác 1 dòng kết thúc bởi '\n' từ dòng byte TCP
// - nếu 2 lệnh bị dính liền trong 1 gói TCP ("CMD1\nCMD2\n"): chỉ đọc đến hết CMD1\n, để lại CMD2\n cho lần gọi sau
// - nếu 1 lệnh bị chia làm nhiều mảnh ("CM" + "D1\n"): vòng lặp chờ đọc ghép đủ cho tới khi gặp '\n'
int RecvLine(int c, char* buffer, int maxLen)
{
    int total = 0;
    char ch = 0;
    memset(buffer, 0, maxLen);

    while (total < maxLen - 1)
    {
        int r = recv(c, &ch, 1, 0);
        if (r <= 0)
        {
            // nếu chưa đọc được byte nào mà kết nối đã đóng -> trả về -1
            if (total == 0)
            {
                return -1;
            }
            break;
        }

        if (ch == '\n')
        {
            break;
        }

        if (ch != '\r')
        {
            buffer[total++] = ch;
        }
    }

    buffer[total] = 0;
    return total;
}
