/**
 * @file main_dialog.c
 * @brief Win32 监控界面 — VS2015 下 MFC/Win32 SDK 开发示例
 *
 * === VS2015 编译 ===
 * 新建 → 项目 → Win32 桌面应用程序
 * 添加此文件，链接 ws2_32.lib
 *
 * === Win32 SDK 知识点 ===
 * 1. 窗口类注册与创建
 * 2. 消息循环 (GetMessage/DispatchMessage)
 * 3. 窗口过程函数 (WindowProc)
 * 4. GDI 绘图 (TextOut, Rectangle, 画刷)
 * 5. 定时器 (SetTimer)
 * 6. 列表控件 (ListBox) 显示日志
 */

#ifdef _WIN32
#include <windows.h>
#include <stdio.h>
#include <string.h>

/* 窗口控件 ID */
#define ID_LIST_LOG      1001
#define ID_BUTTON_START  1002
#define ID_BUTTON_STOP   1003
#define ID_BUTTON_EMERG  1004
#define ID_TIMER_REFRESH 1

/* 全局句柄 */
static HWND g_hListLog = NULL;
static HWND g_hWnd = NULL;
static int g_running = 0;

/**
 * 在列表控件中添加日志
 */
void add_log(const char* msg) {
    if (g_hListLog == NULL) return;
    SendMessage(g_hListLog, LB_ADDSTRING, 0, (LPARAM)msg);
    SendMessage(g_hListLog, LB_SETTOPINDEX,
                SendMessage(g_hListLog, LB_GETCOUNT, 0, 0), 0);
}

/**
 * 绘制信号机状态面板
 */
void draw_signal_panel(HDC hdc) {
    /* 示例：绘制 5 个信号机圆圈 */
    static const struct {
        int x, y;
        const char* name;
        int is_green;  /* 1=绿灯 0=红灯 */
    } signals[] = {
        { 50, 50, "S1", 0 },
        { 50, 150, "S2", 0 },
        { 50, 250, "S3", 1 },
        { 50, 350, "X1", 0 },
        { 50, 450, "D1", 0 },
    };

    for (int i = 0; i < 5; i++) {
        /* 选择画刷颜色 */
        HBRUSH brush = CreateSolidBrush(
            signals[i].is_green ? RGB(0, 200, 0) : RGB(200, 0, 0));
        HBRUSH old_brush = (HBRUSH)SelectObject(hdc, brush);

        /* 画圆 */
        Ellipse(hdc, signals[i].x, signals[i].y,
                signals[i].x + 40, signals[i].y + 40);

        SelectObject(hdc, old_brush);
        DeleteObject(brush);

        /* 画名称 */
        TextOut(hdc, signals[i].x + 50, signals[i].y + 10,
                signals[i].name, (int)strlen(signals[i].name));
    }
}

/* 窗口过程函数 */
LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        /* 创建日志列表控件 */
        g_hListLog = CreateWindow("LISTBOX", NULL,
            WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL |
            LBS_NOTIFY,
            300, 30, 400, 500,
            hwnd, (HMENU)ID_LIST_LOG, GetModuleHandle(NULL), NULL);

        /* 创建按钮 */
        CreateWindow("BUTTON", "启动系统",
            WS_CHILD | WS_VISIBLE,
            30, 530, 100, 30,
            hwnd, (HMENU)ID_BUTTON_START, GetModuleHandle(NULL), NULL);

        CreateWindow("BUTTON", "停止系统",
            WS_CHILD | WS_VISIBLE,
            140, 530, 100, 30,
            hwnd, (HMENU)ID_BUTTON_STOP, GetModuleHandle(NULL), NULL);

        CreateWindow("BUTTON", "紧急停车",
            WS_CHILD | WS_VISIBLE,
            250, 530, 100, 30,
            hwnd, (HMENU)ID_BUTTON_EMERG, GetModuleHandle(NULL), NULL);

        /* 设置定时器（每秒刷新） */
        SetTimer(hwnd, ID_TIMER_REFRESH, 1000, NULL);

        add_log("监控系统启动");
        break;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        switch (id) {
        case ID_BUTTON_START:
            g_running = 1;
            add_log("系统已启动");
            break;
        case ID_BUTTON_STOP:
            g_running = 0;
            add_log("系统已停止");
            break;
        case ID_BUTTON_EMERG:
            add_log("!!! 紧急停车 !!!");
            break;
        }
        break;
    }

    case WM_TIMER: {
        if (wParam == ID_TIMER_REFRESH) {
            /* 定时刷新信号机状态面板 */
            InvalidateRect(hwnd, NULL, TRUE);
        }
        break;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);

        /* 绘制标题 */
        TextOut(hdc, 30, 10, "信号机状态监控", (int)strlen("信号机状态监控"));

        /* 绘制信号机面板 */
        draw_signal_panel(hdc);

        EndPaint(hwnd, &ps);
        break;
    }

    case WM_DESTROY:
        KillTimer(hwnd, ID_TIMER_REFRESH);
        PostQuitMessage(0);
        break;

    default:
        return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

/**
 * Win32 应用程序入口
 */
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
                    LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance; (void)lpCmdLine;

    /* 注册窗口类 */
    const char CLASS_NAME[] = "SignalMonitorWindow";

    WNDCLASS wc = { 0 };
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = CLASS_NAME;

    RegisterClass(&wc);

    /* 创建窗口 */
    g_hWnd = CreateWindow(CLASS_NAME, "轨道交通信号联锁监控 — VS2015",
        WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 780, 620,
        NULL, NULL, hInstance, NULL);

    if (g_hWnd == NULL) return 1;

    ShowWindow(g_hWnd, nCmdShow);

    /* 消息循环 */
    MSG msg = { 0 };
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}

#else
/* 非 Windows 平台：空桩 */
int main(void) {
    fprintf(stderr, "Win32 UI 仅支持 Windows 平台\n");
    fprintf(stderr, "请在 VS2015 中编译此文件\n");
    return 0;
}
#endif /* _WIN32 */
