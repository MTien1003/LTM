#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdarg.h>
#include <pthread.h>

// khởi tạo mutex cho bộ ghi log
void InitLogger();

// ghi log ra màn hình và vào file server.log kèm thời gian thực
void WriteLog(const char* format, ...);

// giải phóng mutex ghi log
void CloseLogger();

#endif
