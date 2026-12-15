// Module 6: Ghi log hoạt động của hệ thống (Thread-safe Logger)
#include "logger.h"

pthread_mutex_t* g_logMutex = NULL;
const char* LOG_FILE = "server.log";

void InitLogger()
{
    if (g_logMutex == NULL)
    {
        g_logMutex = (pthread_mutex_t*)calloc(1, sizeof(pthread_mutex_t));
        pthread_mutex_init(g_logMutex, NULL);
    }
}

void WriteLog(const char* format, ...)
{
    if (g_logMutex != NULL)
    {
        pthread_mutex_lock(g_logMutex);
    }

    // lấy thời gian hiện tại
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    char timeStr[64] = { 0 };
    strftime(timeStr, sizeof(timeStr) - 1, "%Y-%m-%d %H:%M:%S", t);

    // tạo nội dung log từ tham số truyền vào
    char content[2048] = { 0 };
    va_list args;
    va_start(args, format);
    vsnprintf(content, sizeof(content) - 1, format, args);
    va_end(args);

    // in ra màn hình console của server
    printf("[%s] %s\n", timeStr, content);

    // ghi nối vào file server.log
    FILE* f = fopen(LOG_FILE, "a");
    if (f != NULL)
    {
        fprintf(f, "[%s] %s\n", timeStr, content);
        fclose(f);
    }

    if (g_logMutex != NULL)
    {
        pthread_mutex_unlock(g_logMutex);
    }
}

void CloseLogger()
{
    if (g_logMutex != NULL)
    {
        pthread_mutex_destroy(g_logMutex);
        free(g_logMutex);
        g_logMutex = NULL;
    }
}
