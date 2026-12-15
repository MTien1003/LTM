// Module 2: Đăng ký, Quản lý tài khoản và Quản lý phiên (Session Manager)
#include "auth.h"
#include "logger.h"

const char* USER_FILE = "users.txt";

ACCOUNT* g_accounts = NULL;
int g_accountCount = 0;

CLIENT_SESSION* g_sessions = NULL;
int g_sessionCount = 0;

pthread_mutex_t* g_authMutex = NULL;

// nạp danh sách tài khoản đã lưu từ file users.txt khi server khởi động
void LoadAccounts()
{
    FILE* f = fopen(USER_FILE, "r");
    if (f != NULL)
    {
        while (!feof(f))
        {
            char user[128] = { 0 };
            char pass[128] = { 0 };
            if (fscanf(f, "%127s %127s", user, pass) == 2)
            {
                g_accounts = (ACCOUNT*)realloc(g_accounts, (g_accountCount + 1) * sizeof(ACCOUNT));
                strcpy(g_accounts[g_accountCount].username, user);
                strcpy(g_accounts[g_accountCount].password, pass);
                g_accountCount++;
            }
        }
        fclose(f);
    }
    WriteLog("AUTH: Loaded %d accounts from %s", g_accountCount, USER_FILE);
}

void InitAuth()
{
    if (g_authMutex == NULL)
    {
        g_authMutex = (pthread_mutex_t*)calloc(1, sizeof(pthread_mutex_t));
        pthread_mutex_init(g_authMutex, NULL);
    }
    LoadAccounts();
}

void CloseAuth()
{
    if (g_authMutex != NULL)
    {
        pthread_mutex_destroy(g_authMutex);
        free(g_authMutex);
        g_authMutex = NULL;
    }
    if (g_accounts != NULL)
    {
        free(g_accounts);
        g_accounts = NULL;
        g_accountCount = 0;
    }
    if (g_sessions != NULL)
    {
        free(g_sessions);
        g_sessions = NULL;
        g_sessionCount = 0;
    }
}

void AddSession(int sock, const char* ip, int port)
{
    pthread_mutex_lock(g_authMutex);
    g_sessions = (CLIENT_SESSION*)realloc(g_sessions, (g_sessionCount + 1) * sizeof(CLIENT_SESSION));
    memset(&g_sessions[g_sessionCount], 0, sizeof(CLIENT_SESSION));
    g_sessions[g_sessionCount].sock = sock;
    strcpy(g_sessions[g_sessionCount].ip, ip);
    g_sessions[g_sessionCount].port = port;
    g_sessions[g_sessionCount].isLoggedIn = 0;
    g_sessions[g_sessionCount].roomId = -1;
    g_sessionCount++;
    pthread_mutex_unlock(g_authMutex);
}

void RemoveSession(int sock)
{
    pthread_mutex_lock(g_authMutex);
    for (int i = 0; i < g_sessionCount; i++)
    {
        if (g_sessions[i].sock == sock)
        {
            if (g_sessions[i].isLoggedIn == 1)
            {
                WriteLog("SESSION: Auto-logout user '%s' due to disconnect (socket=%d)", g_sessions[i].username, sock);
            }
            for (int j = i; j < g_sessionCount - 1; j++)
            {
                g_sessions[j] = g_sessions[j + 1];
            }
            g_sessionCount--;
            break;
        }
    }
    pthread_mutex_unlock(g_authMutex);
}

int GetSession(int sock, CLIENT_SESSION* outSession)
{
    int found = 0;
    pthread_mutex_lock(g_authMutex);
    for (int i = 0; i < g_sessionCount; i++)
    {
        if (g_sessions[i].sock == sock)
        {
            *outSession = g_sessions[i];
            found = 1;
            break;
        }
    }
    pthread_mutex_unlock(g_authMutex);
    return found;
}

void SetSessionRoom(int sock, int roomId)
{
    pthread_mutex_lock(g_authMutex);
    for (int i = 0; i < g_sessionCount; i++)
    {
        if (g_sessions[i].sock == sock)
        {
            g_sessions[i].roomId = roomId;
            break;
        }
    }
    pthread_mutex_unlock(g_authMutex);
}

int RegisterAccount(const char* username, const char* password)
{
    pthread_mutex_lock(g_authMutex);

    // kiểm tra tài khoản đã tồn tại chưa
    for (int i = 0; i < g_accountCount; i++)
    {
        if (strcmp(g_accounts[i].username, username) == 0)
        {
            pthread_mutex_unlock(g_authMutex);
            return 0;
        }
    }

    // thêm vào danh sách trong bộ nhớ
    g_accounts = (ACCOUNT*)realloc(g_accounts, (g_accountCount + 1) * sizeof(ACCOUNT));
    strcpy(g_accounts[g_accountCount].username, username);
    strcpy(g_accounts[g_accountCount].password, password);
    g_accountCount++;

    // lưu xuống file users.txt
    FILE* f = fopen(USER_FILE, "a");
    if (f != NULL)
    {
        fprintf(f, "%s %s\n", username, password);
        fclose(f);
    }

    pthread_mutex_unlock(g_authMutex);
    return 1;
}

int LoginSession(int sock, const char* username, const char* password)
{
    pthread_mutex_lock(g_authMutex);

    // 1. tìm phiên của socket hiện tại
    int sessionIdx = -1;
    for (int i = 0; i < g_sessionCount; i++)
    {
        if (g_sessions[i].sock == sock)
        {
            sessionIdx = i;
            break;
        }
    }

    if (sessionIdx == -1 || g_sessions[sessionIdx].isLoggedIn == 1)
    {
        pthread_mutex_unlock(g_authMutex);
        return -1; // phiên này đã đăng nhập rồi
    }

    // 2. kiểm tra tài khoản và mật khẩu
    int accIdx = -1;
    for (int i = 0; i < g_accountCount; i++)
    {
        if (strcmp(g_accounts[i].username, username) == 0)
        {
            accIdx = i;
            break;
        }
    }

    if (accIdx == -1)
    {
        pthread_mutex_unlock(g_authMutex);
        return -2; // tài khoản không tồn tại
    }

    if (strcmp(g_accounts[accIdx].password, password) != 0)
    {
        pthread_mutex_unlock(g_authMutex);
        return -3; // sai mật khẩu
    }

    // 3. kiểm tra tài khoản này có đang đăng nhập ở một socket khác không
    for (int i = 0; i < g_sessionCount; i++)
    {
        if (g_sessions[i].isLoggedIn == 1 && strcmp(g_sessions[i].username, username) == 0)
        {
            pthread_mutex_unlock(g_authMutex);
            return -4; // tài khoản đang online ở nơi khác
        }
    }

    // 4. cập nhật trạng thái đăng nhập cho phiên
    g_sessions[sessionIdx].isLoggedIn = 1;
    strcpy(g_sessions[sessionIdx].username, username);
    g_sessions[sessionIdx].roomId = -1;

    pthread_mutex_unlock(g_authMutex);
    return 1;
}

int LogoutSession(int sock, char* outUsername)
{
    pthread_mutex_lock(g_authMutex);
    for (int i = 0; i < g_sessionCount; i++)
    {
        if (g_sessions[i].sock == sock)
        {
            if (g_sessions[i].isLoggedIn == 0)
            {
                pthread_mutex_unlock(g_authMutex);
                return 0;
            }
            if (outUsername != NULL)
            {
                strcpy(outUsername, g_sessions[i].username);
            }
            g_sessions[i].isLoggedIn = 0;
            memset(g_sessions[i].username, 0, sizeof(g_sessions[i].username));
            g_sessions[i].roomId = -1;
            pthread_mutex_unlock(g_authMutex);
            return 1;
        }
    }
    pthread_mutex_unlock(g_authMutex);
    return 0;
}
