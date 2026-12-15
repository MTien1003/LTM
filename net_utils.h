#ifndef NET_UTILS_H
#define NET_UTILS_H

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <string.h>
#include <unistd.h>

#define SOCKADDR_IN struct sockaddr_in 
#define SOCKADDR struct sockaddr 

// gửi đủ len byte dữ liệu qua socket TCP
int Send(int c, char* data, int len);

// gửi 1 dòng thông điệp (tự động thêm \n nếu chưa có)
int SendLine(int c, char* msg);

// nhận 1 dòng thông điệp kết thúc bởi '\n' (xử lý dính gói & phân mảnh gói TCP)
// trả về: số ký tự đọc được (>= 0), hoặc -1 nếu client đóng kết nối / lỗi
int RecvLine(int c, char* buffer, int maxLen);

#endif
