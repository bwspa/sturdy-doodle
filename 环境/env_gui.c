/*
 * 环境监测数据记录与统计分析系统 —— 桌面窗口版 (Win32 / C99)
 * 纯 C + Windows 原生控件，无网页、无浏览器、无第三方库，双击即运行。
 * 与控制台版共用本地数据文件：
 *   env_stations.txt / env_records.txt / env_config.txt
 *
 * 编译：gcc -municode -mwindows env_gui.c -o env_gui.exe -lcomctl32 -lshell32 -lcomdlg32
 */

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

/* 将所有系统提示框统一为与界面一致的自定义样式 */
static HWND make_ctrl(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style,
                      int x, int y, int w, int h, int id, HFONT font);
static int ui_message_box(HWND owner, const wchar_t *text, const wchar_t *caption, UINT type);
static void apply_window_layout(HWND hwnd);
#define MessageBoxW ui_message_box

#define MAX_STATIONS 50
#define MAX_RECORDS  2000
#define MAX_ITEMS    16
#define NAME_LEN     64
#define LOC_LEN      96
#define UNIT_LEN     24
#define TIME_LEN     32
#define LINE_LEN     512

#define F_STATIONS "env_stations.txt"
#define F_RECORDS  "env_records.txt"
#define F_CONFIG   "env_config.txt"
#define F_LOGIN    "env_login.txt"
#define F_REPORT   "env_report.txt"
#define F_CSV      "env_data.csv"

#define CLIENT_W 1180
#define CLIENT_H 748
#define SIDE_W   216

/* 控件 ID */
#define ID_NAV0   2000
#define ID_EXIT    2008
#define ID_ACT0    3000
#define ID_EDT0    3200
#define ID_CMB0    3300
#define ID_LBL0    3400
#define ID_LIST    3500
#define ID_STATUSB 3501
#define ID_QUICKADD 4000
#define ID_PANEL_OK     4511
#define ID_PANEL_CANCEL 4512

/* 录入弹窗控件 ID */
#define ID_DLG_STATION 4100
#define ID_DLG_ITEM    4101
#define ID_DLG_VALUE   4102
#define ID_DLG_TIME    4103
#define ID_DLG_OK      4104
#define ID_DLG_CANCEL  4105

/* 登录窗口控件 ID */
#define ID_LOGIN_USER    4200
#define ID_LOGIN_PASS   4201
#define ID_LOGIN_OK     4202
#define ID_LOGIN_CANCEL 4203
#define ID_LOGIN_HINT   4204
#define ID_LOGIN_REMEMBER 4205

/* 报表预览窗口控件 ID */
#define ID_REP_TITLE 4310
#define ID_REP_TEXT  4311
#define ID_REP_SAVE  4312
#define ID_REP_CLOSE 4313
#define ID_MSG_OK    4400
#define ID_MSG_YES   4401
#define ID_MSG_NO    4402

/* ---------------- 数据结构 ---------------- */

typedef struct {
    int id; char code[16]; char name[NAME_LEN]; char location[LOC_LEN];
    char type[NAME_LEN]; char factors[128]; char owner[32];
    double online; char status[16];
} Station;
typedef struct {
    int id, station_id; char item[NAME_LEN]; double value;
    char unit[UNIT_LEN]; char datetime[TIME_LEN]; int alert, handled;
} Record;
typedef struct {
    char item[NAME_LEN]; double limit;      /* 上限，-1 表示无上限 */
    char unit[UNIT_LEN]; double low;        /* 下限，0 表示无下限 */
    char type[16]; char note[64];
} Threshold;

typedef struct {
    Station stations[MAX_STATIONS]; int station_count, next_station_id;
    Record  records[MAX_RECORDS];   int record_count,  next_record_id;
    Threshold limits[MAX_ITEMS];    int limit_count;
} AppData;

static AppData g_data;
static int g_view = 0;
static int g_sel_map[MAX_RECORDS];
static int g_filter_on = 0;          /* 查询视图是否处于筛选结果 */

static HWND hList, hStatus, hTitle, hSub, hFrame;
static HWND hNav[8], hExit, hSideLabel[3], hSideFoot;
static HWND hLbl[3], hEdt[3], hCmb[2], hAct[4], hTimeLbl, hTimeEdt, hQuickBtn;

/* 操作区页面（弹窗） */
static HWND g_panel = NULL;
static int  g_panel_done = 0;
static wchar_t g_panel_buf[4][NAME_LEN];   /* 弹窗输入文字缓存，按页面保留 */
static int  g_panel_sel[2];                /* 弹窗下拉选择缓存 */
static char g_query_item[NAME_LEN];        /* 查询视图选中的项目名，空串为全部 */
static HFONT hFont, hFontBold, hFontBig;
static HWND g_main_hwnd = NULL;

/* 主窗口控件逻辑坐标登记，用于全屏缩放时重新布局 */
typedef struct { HWND hw; int x, y, w, h; int fk; } CtrlRec;
static CtrlRec g_ctrl_rec[160];
static int g_ctrl_n = 0;
static HBRUSH hBrushSide, hBrushHi, hBrushBtn;
static HBRUSH hBrushCard, hBrushBg, hBrushBlue, hBrushStatus, hBrushSoft;
static HPEN hPenLine, hPenBlue;

/* 主题色：深色数据看板，青蓝为主强调色 */
#define C_SIDE_TOP   RGB(15, 26, 46)
#define C_SIDE_BOT   RGB(12, 21, 38)
#define C_BG         RGB(244, 247, 251)
#define C_CARD       RGB(255, 255, 255)
#define C_CARD_ALT   RGB(248, 250, 253)
#define C_LINE       RGB(226, 232, 240)
#define C_BLUE       RGB(37, 99, 235)
#define C_BLUE_LT    RGB(59, 130, 246)
#define C_TXT        RGB(17, 24, 39)
#define C_MUTE       RGB(107, 119, 138)
#define C_STATUS_BG  RGB(233, 246, 239)
#define C_ACCENT     RGB(37, 99, 235)
#define C_GREEN      RGB(16, 160, 108)
#define C_RED        RGB(229, 62, 62)
#define C_ORANGE     RGB(234, 138, 30)
#define C_NAV_SEL_A  RGB(31, 58, 108)
#define C_NAV_SEL_B  RGB(24, 45, 84)
#define C_BAR_BG     RGB(229, 235, 245)

/* ---------------- 高 DPI 高清渲染 ----------------
 * 未声明 DPI 感知时，Windows 会把整个窗口的位图放大 1.25/1.5 倍，文字发虚。
 * 这里声明 Per-Monitor v2 感知，并把所有逻辑像素按实际 DPI 放大后原生绘制。 */
static double g_scale = 1.0;      /* DPI 缩放 */
static double g_layout = 1.0;     /* 窗口最大化时按客户区尺寸整体放大 */
static int g_offx = 0, g_offy = 0; /* 放大后布局居中偏移 */
static int g_init_w = 0, g_init_h = 0; /* 首次打开时的窗口外框尺寸 */
static int PX(int v) { return (int)(v * g_scale * g_layout + (v >= 0 ? 0.5 : -0.5)); }

static void enable_dpi_awareness(void)
{
    HMODULE lib = LoadLibraryW(L"user32.dll");
    if (lib) {
        typedef BOOL (WINAPI *fn_ctx)(void *);
        typedef BOOL (WINAPI *fn_sys)(void);
        fn_ctx set_ctx = (fn_ctx)(void *)GetProcAddress(lib, "SetProcessDpiAwarenessContext");
        /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 == (void *)-4 */
        if (set_ctx && set_ctx((void *)(INT_PTR)-4)) { FreeLibrary(lib); return; }
        {
            fn_sys set_sys = (fn_sys)(void *)GetProcAddress(lib, "SetProcessDPIAware");
            if (set_sys) set_sys();
        }
        FreeLibrary(lib);
    }
}

static void init_dpi_scale(void)
{
    HDC dc = GetDC(NULL);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(NULL, dc);
    if (dpi < 96) dpi = 96;
    g_scale = dpi / 96.0;
}

static void fill_round(HDC dc, const RECT *r, int radius, HBRUSH br, HPEN pen)
{
    HGDIOBJ ob, op;
    ob = SelectObject(dc, br);
    op = SelectObject(dc, pen ? pen : (HPEN)GetStockObject(NULL_PEN));
    RoundRect(dc, r->left, r->top, r->right, r->bottom, PX(radius), PX(radius));
    SelectObject(dc, ob);
    SelectObject(dc, op);
}

/* 为扁平输入框绘制浅色圆角外框，替代原生灰色 WS_BORDER */
static void draw_input_border(HDC dc, HWND parent, HWND ctrl)
{
    RECT r; POINT o = { 0, 0 }; HBRUSH b;
    if (!ctrl || !IsWindowVisible(ctrl)) return;
    GetWindowRect(ctrl, &r);
    ClientToScreen(parent, &o);
    r.left -= o.x + 1; r.top -= o.y + 1;
    r.right -= o.x - 1; r.bottom -= o.y - 1;
    b = CreateSolidBrush(RGB(203, 213, 225));
    fill_round(dc, &r, 5, b, NULL);
    DeleteObject(b);
}

/* 渐变画刷缓存：避免每次重绘反复创建/销毁几十个 GDI 对象导致卡顿 */
#define GRAD_STEPS_MAX 128
#define GRAD_CACHE_MAX 8
static struct {
    COLORREF from, to;
    int vertical, steps;
    HBRUSH br[GRAD_STEPS_MAX];
} g_grad[GRAD_CACHE_MAX];
static int g_grad_count = 0;

static HBRUSH *grad_brushes(COLORREF from, COLORREF to, int vertical, int n, int *dynamic)
{
    int i;
    if (n > GRAD_STEPS_MAX) n = GRAD_STEPS_MAX;
    if (n < 8) n = 8;
    for (i = 0; i < g_grad_count; ++i)
        if (g_grad[i].from == from && g_grad[i].to == to &&
            g_grad[i].vertical == vertical && g_grad[i].steps == n) {
            *dynamic = 0;
            return g_grad[i].br;
        }
    if (g_grad_count < GRAD_CACHE_MAX) {
        int slot = g_grad_count++;
        g_grad[slot].from = from; g_grad[slot].to = to;
        g_grad[slot].vertical = vertical; g_grad[slot].steps = n;
        for (i = 0; i < n; ++i) {
            int a = i * 255 / (n - 1), b = 255 - a;
            g_grad[slot].br[i] = CreateSolidBrush(RGB(
                (GetRValue(from) * b + GetRValue(to) * a) / 255,
                (GetGValue(from) * b + GetGValue(to) * a) / 255,
                (GetBValue(from) * b + GetBValue(to) * a) / 255));
        }
        *dynamic = 0;
        return g_grad[slot].br;
    }
    {
        HBRUSH *tmp = (HBRUSH *)malloc(sizeof(HBRUSH) * (size_t)n);
        for (i = 0; i < n; ++i) {
            int a = i * 255 / (n - 1), b = 255 - a;
            tmp[i] = CreateSolidBrush(RGB(
                (GetRValue(from) * b + GetRValue(to) * a) / 255,
                (GetGValue(from) * b + GetGValue(to) * a) / 255,
                (GetBValue(from) * b + GetBValue(to) * a) / 255));
        }
        *dynamic = n;
        return tmp;
    }
}

static void draw_gradient_rect(HDC dc, const RECT *r, COLORREF from, COLORREF to, int vertical)
{
    int i, n = 48, dynamic = 0;   /* 固定步数，避免布局缩放时反复重建渐变画刷 */
    RECT rr;
    int span = vertical ? (r->bottom - r->top) : (r->right - r->left);
    HBRUSH *br = grad_brushes(from, to, vertical, n, &dynamic);
    if (!br) return;
    if (n > GRAD_STEPS_MAX) n = GRAD_STEPS_MAX;
    if (n < 8) n = 8;
    for (i = 0; i < n; ++i) {
        if (vertical) SetRect(&rr, r->left, r->top + span * i / n, r->right, r->top + span * (i + 1) / n + 1);
        else SetRect(&rr, r->left + span * i / n, r->top, r->left + span * (i + 1) / n + 1, r->bottom);
        FillRect(dc, &rr, br[i]);
    }
    if (dynamic > 0) {
        for (i = 0; i < dynamic; ++i) DeleteObject(br[i]);
        free(br);
    }
}

/* 统一的按钮自绘 */
static void paint_button(LPDRAWITEMSTRUCT d)
{
    wchar_t txt[128];
    RECT r = d->rcItem;
    int id = d->CtlID;
    HDC dc = d->hDC;
    SetBkMode(dc, TRANSPARENT);
    GetWindowTextW(d->hwndItem, txt, 128);
    FillRect(dc, &r, (d->CtlID >= ID_NAV0 && d->CtlID < ID_NAV0 + 8) || d->CtlID == ID_EXIT
                      ? hBrushSide : hBrushBg);

    if (id >= ID_NAV0 && id < ID_NAV0 + 8) {
        int v = id - ID_NAV0;
        if (v == g_view) {
            draw_gradient_rect(dc, &r, C_NAV_SEL_A, C_NAV_SEL_B, 0);
            { RECT bar = { r.left, r.top + PX(6), r.left + PX(4), r.bottom - PX(6) };
              HBRUSH b = CreateSolidBrush(C_ACCENT);
              FillRect(dc, &bar, b); DeleteObject(b); }
            SetTextColor(dc, RGB(255, 255, 255));
            SelectObject(dc, hFontBold);
        } else {
            HBRUSH b = CreateSolidBrush((d->itemState & ODS_SELECTED) ? RGB(34, 58, 100) : RGB(20, 34, 56));
            HPEN p = CreatePen(PS_SOLID, 1, RGB(38, 60, 92));
            fill_round(dc, &r, 10, b, p);
            DeleteObject(b); DeleteObject(p);
            SetTextColor(dc, RGB(189, 203, 224));
            SelectObject(dc, hFont);
        }
        DrawTextW(dc, txt, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        return;
    }
    if (id == ID_EXIT) {
        RECT rr = r;
        HBRUSH b = CreateSolidBrush(RGB(38, 55, 82));
        HPEN p = CreatePen(PS_SOLID, 1, RGB(60, 80, 110));
        fill_round(dc, &rr, 9, b, p);
        DeleteObject(b); DeleteObject(p);
        SetTextColor(dc, RGB(255, 185, 180));
        SelectObject(dc, hFont);
        DrawTextW(dc, txt, -1, &rr, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        return;
    }
    if (id == ID_QUICKADD || id == ID_DLG_OK || id == ID_ACT0 || id == ID_LOGIN_OK ||
        id == ID_REP_SAVE || id == ID_MSG_OK || id == ID_MSG_YES || id == ID_PANEL_OK) {
        RECT rr = { r.left, r.top, r.right - PX(1), r.bottom - PX(1) };
        HBRUSH b = CreateSolidBrush((d->itemState & ODS_SELECTED) ? RGB(29, 78, 191) : C_BLUE);
        HPEN p = CreatePen(PS_SOLID, 1, C_BLUE);
        fill_round(dc, &rr, 9, b, p);
        DeleteObject(b); DeleteObject(p);
        SetTextColor(dc, RGB(255, 255, 255));
        SelectObject(dc, hFontBold);
        DrawTextW(dc, txt, -1, &rr, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        return;
    }
    if ((id > ID_ACT0 && id < ID_ACT0 + 4) || id == ID_DLG_CANCEL ||
        id == ID_LOGIN_CANCEL || id == ID_REP_CLOSE || id == ID_MSG_NO ||
        id == ID_PANEL_CANCEL) {
        RECT rr = { r.left, r.top, r.right - PX(1), r.bottom - PX(1) };
        HBRUSH b = CreateSolidBrush((d->itemState & ODS_SELECTED) ? RGB(226, 235, 250) : C_CARD);
        HPEN p = CreatePen(PS_SOLID, 1, C_LINE);
        fill_round(dc, &rr, 9, b, p);
        DeleteObject(b); DeleteObject(p);
        SetTextColor(dc, C_TXT);
        SelectObject(dc, hFont);
        DrawTextW(dc, txt, -1, &rr, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        return;
    }
}

/* 列表表头自绘：与主界面蓝青色带、蓝色按钮保持同一视觉风格 */
static WNDPROC g_header_orig_proc = NULL;

static LRESULT CALLBACK HeaderProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND) return TRUE;
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        HWND lv = GetParent(hwnd);
        RECT r;
        int count, i, x = 0;
        GetClientRect(hwnd, &r);
        draw_gradient_rect(dc, &r, RGB(247, 249, 252), RGB(241, 245, 251), 0);
        count = (int)SendMessageW(hwnd, HDM_GETITEMCOUNT, 0, 0);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(100, 116, 139));
        SelectObject(dc, hFontBold);
        for (i = 0; i < count; ++i) {
            HDITEMW hi; wchar_t txt[128]; RECT cr;
            int w = (int)SendMessageW(lv, LVM_GETCOLUMNWIDTH, (WPARAM)i, 0);
            memset(&hi, 0, sizeof(hi));
            hi.mask = HDI_TEXT; hi.pszText = txt; hi.cchTextMax = 128;
            SendMessageW(hwnd, HDM_GETITEMW, (WPARAM)i, (LPARAM)&hi);
            txt[127] = 0;
            SetRect(&cr, x + PX(8), r.top, x + w - PX(2), r.bottom);
            DrawTextW(dc, txt, -1, &cr, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
            if (i < count - 1) {
                RECT div; HBRUSH b;
                SetRect(&div, x + w - 1, r.top, x + w, r.bottom);
                b = CreateSolidBrush(RGB(226, 232, 240));
                FillRect(dc, &div, b);
                DeleteObject(b);
            }
            x += w;
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    return CallWindowProcW(g_header_orig_proc, hwnd, msg, wp, lp);
}

/* ---------------- 统一样式提示/警告框 ---------------- */

static HWND g_msg = NULL;
static int  g_msg_done = 0;
static int  g_msg_result = IDOK;
static const wchar_t *g_msg_text = NULL;
static const wchar_t *g_msg_title = NULL;
static int  g_msg_kind = 0;   /* 0 信息 1 警告 2 错误 3 询问 */

static LRESULT CALLBACK MsgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_MSG_OK || id == ID_MSG_YES || id == ID_MSG_NO) {
            g_msg_result = (id == ID_MSG_YES) ? IDYES : (id == ID_MSG_NO) ? IDNO : IDOK;
            g_msg_done = 1;
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        RECT r, card, icon;
        COLORREF col = C_BLUE;
        const wchar_t *sym = L"i";
        HBRUSH b;
        GetClientRect(hwnd, &r);
        FillRect(dc, &r, hBrushBg);
        SetRect(&r, 0, 0, r.right, PX(4));
        draw_gradient_rect(dc, &r, C_BLUE, RGB(6, 182, 212), 0);
        SetRect(&card, PX(10), PX(10), r.right - PX(10), r.bottom - PX(10));
        fill_round(dc, &card, 12, hBrushCard, hPenLine);
        if (g_msg_kind == 1) { col = RGB(245, 158, 11); sym = L"!"; }
        else if (g_msg_kind == 2) { col = RGB(239, 68, 68); sym = L"!"; }
        else if (g_msg_kind == 3) { col = C_BLUE; sym = L"?"; }
        SetRect(&icon, PX(30), PX(38), PX(66), PX(74));
        b = CreateSolidBrush(col);
        fill_round(dc, &icon, 10, b, NULL);
        DeleteObject(b);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        SelectObject(dc, hFontBig);
        DrawTextW(dc, sym, -1, &icon, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        if (((LPDRAWITEMSTRUCT)lp)->CtlType == ODT_BUTTON) {
            paint_button((LPDRAWITEMSTRUCT)lp);
            return TRUE;
        }
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        int cid = GetDlgCtrlID((HWND)lp);
        SetTextColor(dc, cid == 4410 ? C_TXT : C_MUTE);
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_CLOSE:
        g_msg_result = IDCANCEL;
        g_msg_done = 1;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_msg = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static int ui_message_box(HWND owner, const wchar_t *text, const wchar_t *caption, UINT type)
{
    WNDCLASSW wc; MSG msg; RECT pr;
    int w = 420, h = 188, x, y;
    int yesno = (type & MB_YESNO) != 0;
    HINSTANCE hInst;
    HWND parent = owner;

    if (!parent) parent = hList ? GetParent(hList) : NULL;
    hInst = parent ? (HINSTANCE)GetWindowLongPtrW(parent, GWLP_HINSTANCE) : GetModuleHandleW(NULL);
    if (text && wcslen(text) > 24) w = 520;
    if (g_msg) { SetForegroundWindow(g_msg); return IDOK; }

    g_msg_text = text ? text : L"";
    g_msg_title = caption ? caption : L"提示";
    g_msg_kind = (type & MB_ICONERROR) ? 2 :
                 (type & MB_ICONWARNING) ? 1 :
                 (type & MB_ICONQUESTION) ? 3 : 0;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = MsgProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"EnvMsgBox";
    RegisterClassW(&wc);

    if (parent && GetWindowRect(parent, &pr)) {
        x = pr.left + ((pr.right - pr.left) - w) / 2;
        y = pr.top  + ((pr.bottom - pr.top) - h) / 2;
    } else {
        x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
        y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    }
    g_msg = CreateWindowW(L"EnvMsgBox", g_msg_title,
                          WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                          x, y, w, h, parent, NULL, hInst, NULL);
    if (!g_msg) return yesno ? IDNO : IDOK;

    make_ctrl(g_msg, L"STATIC", g_msg_title, SS_LEFT, 84, 32, w - 110, 26, 4410, hFontBold);
    make_ctrl(g_msg, L"STATIC", g_msg_text, SS_LEFT | SS_NOPREFIX, 84, 66, w - 110, 60, 4411, hFont);
    if (yesno) {
        make_ctrl(g_msg, L"BUTTON", L"是", BS_OWNERDRAW, w - 264, 138, 110, 32, ID_MSG_YES, hFontBold);
        make_ctrl(g_msg, L"BUTTON", L"否", BS_OWNERDRAW, w - 138, 138, 110, 32, ID_MSG_NO, hFont);
    } else {
        make_ctrl(g_msg, L"BUTTON", L"确定", BS_OWNERDRAW, w / 2 - 55, 138, 110, 32, ID_MSG_OK, hFontBold);
    }

    if (parent) EnableWindow(parent, FALSE);
    ShowWindow(g_msg, SW_SHOWNORMAL);
    UpdateWindow(g_msg);
    g_msg_done = 0;
    g_msg_result = IDOK;
    while (g_msg_done == 0 && GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (parent) { EnableWindow(parent, TRUE); SetForegroundWindow(parent); }
    return g_msg_result;
}

/* 录入弹窗（模态对话框） */
static HWND g_modal = NULL;
static int  g_modal_done = 0;
static HWND g_dlg[6];

/* 登录窗口 */
static HWND g_login = NULL;
static int  g_login_done = 0;
static HWND g_login_ctrl[4], g_login_hint, g_login_remember;
static WNDPROC g_remember_orig_proc = NULL;

static HWND g_report = NULL;
static int  g_report_done = 0;
static HWND g_report_edit;
static char *g_report_text = NULL;   /* UTF-8 报表内容 */
static HFONT hFontReport = NULL;
static wchar_t g_login_user[64] = L"";

#define LOGIN_USER L"admin"
#define LOGIN_PASS L"123456"

static const wchar_t *NAV_NAMES[8] = {
    L"1  总览驾驶舱", L"2  监测站点管理", L"3  监测数据录入", L"4  数据查询与明细",
    L"5  统计分析", L"6  超标预警管理", L"7  报表中心", L"8  系统设置与数据管理"
};
static const wchar_t *VIEW_TITLE[8] = {
    L"总览驾驶舱", L"监测站点管理", L"监测数据录入", L"数据查询与明细",
    L"统计分析", L"超标预警管理", L"报表中心", L"系统设置与数据管理"
};
static const wchar_t *VIEW_SUB[8] = {
    L"环境质量实时监测概况与异常快报",
    L"管理空气、水质、噪声监测点位及其基础信息",
    L"按站点匹配因子与单位，快速录入并即时判定超标",
    L"多维度检索监测数据，支持编辑与导出",
    L"均值、波动、达标率、站点对比与相关性分析",
    L"分级预警自动生成与处置闭环",
    L"日报 / 周报 / 月报一键生成与打印",
    L"限值配置、数据导入导出与本地维护",
};

/* ---------------- 编码与工具 ---------------- */

static wchar_t *u2w(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = (wchar_t *)malloc(sizeof(wchar_t) * (size_t)(n > 0 ? n : 1));
    if (!w) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    if (n <= 0) w[0] = 0;
    return w;
}
static char *w2u(const wchar_t *w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s = (char *)malloc((size_t)(n > 0 ? n : 1));
    if (!s) return NULL;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    if (n <= 0) s[0] = 0;
    return s;
}
static void set_text(HWND h, const wchar_t *t) { SendMessageW(h, WM_SETTEXT, 0, (LPARAM)t); }
static void get_edit(HWND h, char *buf, size_t size)
{
    wchar_t w[LINE_LEN]; char *u;
    SendMessageW(h, WM_GETTEXT, LINE_LEN - 1, (LPARAM)w);
    u = w2u(w);
    strncpy(buf, u ? u : "", size - 1);
    buf[size - 1] = 0;
    free(u);
}
static wchar_t *num_w(double v) { char b[64]; sprintf(b, "%.6g", v); return u2w(b); }
static wchar_t *int_w(int v)   { char b[32]; sprintf(b, "%d", v);   return u2w(b); }

/* ---------------- 数据层 ---------------- */

static void strip_newline(char *s) { s[strcspn(s, "\r\n")] = 0; }
static void clean_field(char *s)
{
    char *d = s, *p = s;
    while (*p) { if (*p != '|' && *p != '\r' && *p != '\n') *d++ = *p; ++p; }
    *d = 0;
    while (*s == ' ' || *s == '\t') memmove(s, s + 1, strlen(s));
    { size_t n = strlen(s); while (n > 0 && (s[n-1] == ' ' || s[n-1] == '\t')) s[--n] = 0; }
}

/* 与 8 张模块界面图一致的 11 项监测因子（下限 / 上限 / 类型 / 标准说明） */
typedef struct {
    const char *item, *unit, *type, *note;
    double low, high, base, spread;
} FactorDef;
static const FactorDef FACTOR_DEFS[] = {
    {"PM2.5",       "μg/m³", "空气", "细颗粒物 24h 平均二级限值", 0,  75,  34.0, 12.0},
    {"PM10",        "μg/m³", "空气", "可吸入颗粒物 24h 平均二级限值", 0, 150,  63.0, 20.0},
    {"SO2",         "μg/m³", "空气", "二氧化硫 24h 平均二级限值", 0,  150, 15.0,  7.0},
    {"NO2",         "μg/m³", "空气", "二氧化氮 24h 平均二级限值", 0,   80, 27.0, 10.0},
    {"O3",          "μg/m³", "空气", "臭氧日最大 8h 平均二级限值", 0,  160, 87.0, 25.0},
    {"CO",          "mg/m³", "空气", "一氧化碳 24h 平均二级限值", 0,    4,  0.93, 0.30},
    {"pH",          "无量纲", "水质", "地表水 pH 6-9（Ⅲ类）",      6,    9,  7.13, 0.40},
    {"溶解氧 DO",    "mg/L",  "水质", "溶解氧 ≥5 mg/L（Ⅲ类）",    5,   -1,  7.22, 0.80},
    {"化学需氧量 COD", "mg/L", "水质", "化学需氧量 ≤20 mg/L（Ⅲ类）", 0, 20,  9.49, 3.00},
    {"氨氮",        "mg/L",  "水质", "氨氮 ≤1.0 mg/L（Ⅲ类）",    0,    1,  0.44, 0.20},
    {"等效声级 Leq", "dB(A)", "噪声", "昼间 2 类声环境 ≤60 dB(A)", 0,   60, 52.35, 5.00}
};
static const FactorDef *factor_def(const char *item);
static int compute_alert(const AppData *d, const char *item, double value);

static const FactorDef *factor_def(const char *item)
{
    int i;
    for (i = 0; i < (int)(sizeof(FACTOR_DEFS)/sizeof(FACTOR_DEFS[0])); ++i)
        if (strcmp(FACTOR_DEFS[i].item, item) == 0) return &FACTOR_DEFS[i];
    return NULL;
}

typedef struct {
    const char *code, *name, *location, *type, *factors, *owner, *status;
    double online;
} StationDef;
static const StationDef STATION_DEFS[] = {
    {"AQ-01", "城东空气自动站",     "城东片区",   "空气", "PM2.5、PM10、SO2、NO2、O3、CO", "林激", "在线", 99.2},
    {"AQ-02", "城西空气自动站",     "城西片区",   "空气", "PM2.5、PM10、SO2、NO2、O3、CO", "周宁", "在线", 98.6},
    {"AQ-03", "工业园空气站",       "工业开发区", "空气", "PM2.5、PM10、SO2、NO2、O3、CO", "陈默", "在线", 97.4},
    {"WQ-01", "清河水质监测点",     "清河流域",   "水质", "pH、溶解氧 DO、化学需氧量 COD、氨氮", "苏晴", "在线", 99.5},
    {"WQ-02", "南湖水质监测点",     "南湖景区",   "水质", "pH、溶解氧 DO、化学需氧量 COD、氨氮", "许远", "维护", 94.1},
    {"WQ-03", "入江口水质断面",     "入江口",     "水质", "pH、溶解氧 DO、化学需氧量 COD、氨氮", "吴桐", "在线", 98.9},
    {"NS-01", "中心城区噪声点",     "中心城区",   "噪声", "等效声级 Leq",                 "林激", "在线", 99.0},
    {"NS-02", "主干道交通噪声点",   "城南片区",   "噪声", "等效声级 Leq",                 "周宁", "离线", 91.2}
};
static const char *AIR_FACTORS[6] = { "PM2.5", "PM10", "SO2", "NO2", "O3", "CO" };
static const char *WATER_FACTORS[4] = { "pH", "溶解氧 DO", "化学需氧量 COD", "氨氮" };

static unsigned int g_seed = 20261226u;
static double rnd01(void)
{
    g_seed = g_seed * 1103515245u + 12345u;
    return (double)((g_seed >> 16) & 0x7fff) / 32767.0;
}
static double round2(double v) { return (double)((int)(v * 100 + 0.5)) / 100.0; }

/* 演示数据：近 30 天 × 8 站点 × 4 次采样 = 960 条，含 25 条分级超标预警 */
static void seed_records(AppData *d)
{
    char forced[MAX_RECORDS];
    int level[MAX_RECORDS];
    int day, si, slot, k, n = 0;
    memset(forced, 0, sizeof(forced));
    memset(level, 0, sizeof(level));
    g_seed = 20261226u;
    for (k = 0; k < 25; ++k) {
        int idx = (29 - (k * 29) / 24) * 32 + ((k * 7 + 3) % 32);
        if (idx < 0 || idx >= MAX_RECORDS) continue;
        if (forced[idx]) idx = (idx + 37) % 960;
        forced[idx] = 1;
        level[idx] = k < 2 ? 3 : (k < 17 ? 2 : 1);   /* 2 红色 / 15 橙色 / 8 黄色 */
    }
    for (day = 0; day < 30 && n < MAX_RECORDS; ++day) {
        char date[16];
        struct tm t;
        memset(&t, 0, sizeof(t));
        t.tm_year = 126; t.tm_mon = 10; t.tm_mday = 27 + day; t.tm_hour = 8;
        mktime(&t);
        strftime(date, sizeof(date), "%Y-%m-%d", &t);
        for (si = 0; si < d->station_count && n < MAX_RECORDS; ++si) {
            const Station *s = &d->stations[si];
            for (slot = 0; slot < 4 && n < MAX_RECORDS; ++slot) {
                Record *r = &d->records[n];
                const char *item;
                const FactorDef *f;
                if (strcmp(s->type, "空气") == 0)
                    item = AIR_FACTORS[(day * 3 + slot + si) % 6];
                else if (strcmp(s->type, "水质") == 0)
                    item = WATER_FACTORS[(day + slot + si) % 4];
                else
                    item = "等效声级 Leq";
                f = factor_def(item);
                if (!f) continue;
                r->id = n + 1; r->station_id = s->id;
                strncpy(r->item, item, NAME_LEN-1); r->item[NAME_LEN-1] = 0;
                strncpy(r->unit, f->unit, UNIT_LEN-1); r->unit[UNIT_LEN-1] = 0;
                r->value = round2(f->base + (rnd01() - 0.5) * 2 * f->spread);
                if (r->value < 0) r->value = 0;
                sprintf(r->datetime, "%s %02d:00", date, 8 + slot * 4);
                r->alert = compute_alert(d, item, r->value);
                r->handled = 0;
                if (forced[n]) {
                    double e = level[n] == 1 ? 0.06 + rnd01() * 0.12
                             : level[n] == 2 ? 0.25 + rnd01() * 0.20
                                             : 0.52 + rnd01() * 0.12;
                    if (f->low > 0 && rnd01() < 0.35)
                        r->value = round2(f->low * (1 - e));
                    else if (f->high > 0)
                        r->value = round2(f->high * (1 + e));
                    else
                        r->value = round2(f->low * (1 - e));
                    r->alert = 1; r->handled = 0;
                }
                n++;
            }
        }
    }
    d->record_count = n;
    d->next_record_id = n + 1;
}

static void init_defaults(AppData *d)
{
    int i, nf = (int)(sizeof(FACTOR_DEFS)/sizeof(FACTOR_DEFS[0]));
    int ns = (int)(sizeof(STATION_DEFS)/sizeof(STATION_DEFS[0]));
    memset(d, 0, sizeof(*d));
    d->next_station_id = 1; d->next_record_id = 1;
    d->limit_count = nf;
    for (i = 0; i < nf; ++i) {
        Threshold *t = &d->limits[i];
        strncpy(t->item, FACTOR_DEFS[i].item, NAME_LEN-1);
        strncpy(t->unit, FACTOR_DEFS[i].unit, UNIT_LEN-1);
        strncpy(t->type, FACTOR_DEFS[i].type, sizeof(t->type)-1);
        strncpy(t->note, FACTOR_DEFS[i].note, sizeof(t->note)-1);
        t->low = FACTOR_DEFS[i].low;
        t->limit = FACTOR_DEFS[i].high;
    }
    d->station_count = ns;
    for (i = 0; i < ns; ++i) {
        Station *s = &d->stations[i];
        s->id = i + 1;
        strncpy(s->code, STATION_DEFS[i].code, sizeof(s->code)-1);
        strncpy(s->name, STATION_DEFS[i].name, NAME_LEN-1);
        strncpy(s->location, STATION_DEFS[i].location, LOC_LEN-1);
        strncpy(s->type, STATION_DEFS[i].type, NAME_LEN-1);
        strncpy(s->factors, STATION_DEFS[i].factors, sizeof(s->factors)-1);
        strncpy(s->owner, STATION_DEFS[i].owner, sizeof(s->owner)-1);
        strncpy(s->status, STATION_DEFS[i].status, sizeof(s->status)-1);
        s->online = STATION_DEFS[i].online;
    }
    d->next_station_id = ns + 1;
    seed_records(d);
}

static void stats_invalidate(void);

static void save_all(const AppData *d)
{
    FILE *fp; int i;
    stats_invalidate();
    if ((fp = fopen(F_STATIONS, "w"))) {
        for (i = 0; i < d->station_count; ++i) {
            const Station *s = &d->stations[i];
            fprintf(fp, "%d|%s|%s|%s|%s|%s|%s|%.1f|%s\n", s->id, s->code, s->name,
                    s->location, s->type, s->factors, s->owner, s->online, s->status);
        }
        fclose(fp);
    }
    if ((fp = fopen(F_RECORDS, "w"))) {
        for (i = 0; i < d->record_count; ++i) {
            const Record *r = &d->records[i];
            fprintf(fp, "%d|%d|%s|%.6g|%s|%s|%d|%d\n", r->id, r->station_id,
                    r->item, r->value, r->unit, r->datetime, r->alert, r->handled);
        }
        fclose(fp);
    }
    if ((fp = fopen(F_CONFIG, "w"))) {
        for (i = 0; i < d->limit_count; ++i) {
            const Threshold *t = &d->limits[i];
            fprintf(fp, "%s|%.6g|%s|%.6g|%s|%s\n", t->item, t->limit, t->unit,
                    t->low, t->type, t->note);
        }
        fclose(fp);
    }
}

static void load_all(AppData *d)
{
    FILE *fp; char line[LINE_LEN]; char *p, *a, *b, *c, *e, *f, *g;
    init_defaults(d);
    stats_invalidate();
    if ((fp = fopen(F_CONFIG, "r"))) {
        d->limit_count = 0;
        while (fgets(line, sizeof(line), fp) && d->limit_count < MAX_ITEMS) {
            char *v[6]; int nv = 0;
            strip_newline(line);
            for (p = strtok(line, "|"); p && nv < 6; p = strtok(NULL, "|")) v[nv++] = p;
            if (nv >= 3) {
                const FactorDef *fd = factor_def(v[0]);
                Threshold *t = &d->limits[d->limit_count++];
                memset(t, 0, sizeof(*t));
                strncpy(t->item, v[0], NAME_LEN-1); t->item[NAME_LEN-1] = 0;
                t->limit = atof(v[1]);
                strncpy(t->unit, v[2], UNIT_LEN-1); t->unit[UNIT_LEN-1] = 0;
                t->low = nv >= 4 ? atof(v[3]) : (fd ? fd->low : 0);
                strncpy(t->type, nv >= 5 ? v[4] : (fd ? fd->type : "空气"), sizeof(t->type)-1);
                strncpy(t->note, nv >= 6 ? v[5] : (fd ? fd->note : ""), sizeof(t->note)-1);
            }
        }
        fclose(fp);
    }
    if ((fp = fopen(F_STATIONS, "r"))) {
        d->station_count = 0; d->next_station_id = 1;
        while (fgets(line, sizeof(line), fp) && d->station_count < MAX_STATIONS) {
            char *v[9]; int nv = 0;
            strip_newline(line);
            for (p = strtok(line, "|"); p && nv < 9; p = strtok(NULL, "|")) v[nv++] = p;
            if (nv >= 4) {
                Station *s = &d->stations[d->station_count++];
                memset(s, 0, sizeof(*s));
                s->id = atoi(v[0]);
                if (nv >= 9) {
                    strncpy(s->code, v[1], sizeof(s->code)-1);
                    strncpy(s->name, v[2], NAME_LEN-1);
                    strncpy(s->location, v[3], LOC_LEN-1);
                    strncpy(s->type, v[4], NAME_LEN-1);
                    strncpy(s->factors, v[5], sizeof(s->factors)-1);
                    strncpy(s->owner, v[6], sizeof(s->owner)-1);
                    s->online = atof(v[7]);
                    strncpy(s->status, v[8], sizeof(s->status)-1);
                } else {
                    const char *ty = strstr(v[3], "水质") ? "水质" :
                                     (strstr(v[3], "噪声") ? "噪声" : "空气");
                    sprintf(s->code, "%s%02d", strcmp(ty, "空气") == 0 ? "AQ-" :
                            (strcmp(ty, "水质") == 0 ? "WQ-" : "NS-"), d->station_count);
                    strncpy(s->name, v[1], NAME_LEN-1);
                    strncpy(s->location, v[2], LOC_LEN-1);
                    strncpy(s->type, ty, NAME_LEN-1);
                    strncpy(s->factors, strcmp(ty, "空气") == 0
                            ? "PM2.5、PM10、SO2、NO2、O3、CO"
                            : (strcmp(ty, "水质") == 0
                               ? "pH、溶解氧 DO、化学需氧量 COD、氨氮" : "等效声级 Leq"),
                            sizeof(s->factors)-1);
                    strcpy(s->owner, "—");
                    s->online = 99.0;
                    strcpy(s->status, "在线");
                }
                if (s->id >= d->next_station_id) d->next_station_id = s->id + 1;
            }
        }
        fclose(fp);
    }
    if ((fp = fopen(F_RECORDS, "r"))) {
        d->record_count = 0; d->next_record_id = 1;
        while (fgets(line, sizeof(line), fp) && d->record_count < MAX_RECORDS) {
            strip_newline(line);
            p = strtok(line, "|"); a = strtok(NULL, "|"); b = strtok(NULL, "|");
            c = strtok(NULL, "|"); e = strtok(NULL, "|"); f = strtok(NULL, "|"); g = strtok(NULL, "|");
            if (p && a && b && c && e && f && g) {
                Record *r = &d->records[d->record_count++];
                r->id = atoi(p); r->station_id = atoi(a);
                strncpy(r->item, b, NAME_LEN-1); r->item[NAME_LEN-1] = 0;
                r->value = atof(c);
                strncpy(r->unit, e, UNIT_LEN-1); r->unit[UNIT_LEN-1] = 0;
                strncpy(r->datetime, f, TIME_LEN-1); r->datetime[TIME_LEN-1] = 0;
                r->alert = atoi(g);
                { char *h = strtok(NULL, "|"); r->handled = h ? atoi(h) : 0; }
                if (r->id >= d->next_record_id) d->next_record_id = r->id + 1;
            }
        }
        fclose(fp);
    }
}

static const Threshold *find_limit(const AppData *d, const char *item)
{
    int i;
    for (i = 0; i < d->limit_count; ++i)
        if (strcmp(d->limits[i].item, item) == 0) return &d->limits[i];
    return NULL;
}
static int compute_alert(const AppData *d, const char *item, double value)
{
    const Threshold *t = find_limit(d, item);
    if (!t) return 0;
    if (t->limit >= 0 && value > t->limit) return 1;
    if (t->low > 0 && value < t->low) return 1;
    return 0;
}
/* 超标幅度（%）：超上限为正，低于下限为负；非超标返回 0 */
static double alert_deviation(const AppData *d, const Record *r)
{
    const Threshold *t = find_limit(d, r->item);
    if (!t || !r->alert) return 0;
    if (t->limit >= 0 && r->value > t->limit) return (r->value - t->limit) * 100.0 / t->limit;
    if (t->low > 0 && r->value < t->low) return -(t->low - r->value) * 100.0 / t->low;
    return 0;
}
/* 1 黄色 / 2 橙色 / 3 红色 */
static int alert_level(double dev)
{
    double a = dev < 0 ? -dev : dev;
    return a < 20 ? 1 : (a < 50 ? 2 : 3);
}
static const wchar_t *level_name(double dev)
{
    int l = alert_level(dev);
    return l == 3 ? L"红色" : (l == 2 ? L"橙色" : L"黄色");
}
static wchar_t *dev_text(double dev)
{
    wchar_t *w = (wchar_t *)malloc(sizeof(wchar_t) * 64);
    if (w) swprintf(w, 64, L"+%.0f%%", dev);
    return w;
}
/* 标准限值文字，如 "0 ~ 75 μg/m³" 或 "≥ 5 mg/L" */
static wchar_t *limit_text(const Threshold *t)
{
    wchar_t *buf = (wchar_t *)malloc(sizeof(wchar_t) * 128);
    wchar_t *unit = u2w(t->unit);
    if (!buf) { free(unit); return NULL; }
    if (t->limit < 0)
        swprintf(buf, 128, L"≥ %g %ls", t->low, unit ? unit : L"");
    else if (t->low > 0)
        swprintf(buf, 128, L"%g ~ %g %ls", t->low, t->limit, unit ? unit : L"");
    else
        swprintf(buf, 128, L"0 ~ %g %ls", t->limit, unit ? unit : L"");
    free(unit);
    return buf;
}
static void recompute_alerts(AppData *d)
{
    int i;
    for (i = 0; i < d->record_count; ++i) {
        d->records[i].alert = compute_alert(d, d->records[i].item, d->records[i].value);
        if (!d->records[i].alert) d->records[i].handled = 0;
    }
    stats_invalidate();
}
static const Station *find_station(const AppData *d, int id)
{
    int i;
    for (i = 0; i < d->station_count; ++i)
        if (d->stations[i].id == id) return &d->stations[i];
    return NULL;
}
static const char *station_name(const AppData *d, int id)
{
    const Station *s = find_station(d, id);
    return s ? s->name : "(未知站点)";
}
static int count_alerts(const AppData *d, int *handled_out)
{
    int i, n = 0, h = 0;
    for (i = 0; i < d->record_count; ++i)
        if (d->records[i].alert) { n++; if (d->records[i].handled) h++; }
    if (handled_out) *handled_out = h;
    return n;
}
static void now_string(char *buf, size_t size)
{
    time_t t = time(NULL); struct tm *lt = localtime(&t);
    if (lt) strftime(buf, size, "%Y-%m-%d %H:%M", lt);
    else { strncpy(buf, "1970-01-01 00:00", size-1); buf[size-1] = 0; }
}

/* ---------------- 统计聚合缓存 ----------------
 * 图表与表格原本各自全表扫描（一次重绘数十万次比较）。
 * 数据变化后只做一次线性遍历，把通用聚合结果缓存给所有绘制代码复用。 */
#define STAT_DAYS 64
#define RECENT7_FROM_ID 736
typedef struct { int cnt, alerts; double sum, min, max; } Agg;
typedef struct {
    int valid;
    int total, alerts, handled, levels[3], today;
    double sum, mean, max, stddev;
    Agg overall, by_item[MAX_ITEMS], by_station[MAX_STATIONS], by_type[3];
    Agg recent_station[MAX_STATIONS];
    char day[STAT_DAYS][11];
    int day_cnt[STAT_DAYS], day_alert[STAT_DAYS], ndays;
} Stats;
static Stats g_stats;
static const char *TYPE_KEYS[3] = { "空气", "水质", "噪声" };

static void stats_invalidate(void) { g_stats.valid = 0; }
static void agg_add(Agg *a, double v, int alert)
{
    if (a->cnt == 0) a->min = a->max = v;
    else { if (v < a->min) a->min = v; if (v > a->max) a->max = v; }
    a->sum += v; a->cnt++;
    if (alert) a->alerts++;
}
static void stats_rebuild(void)
{
    const AppData *d = &g_data;
    Stats *s = &g_stats;
    int i, j, li, sti, ty, di, n = d->record_count;
    char today[32];
    double var = 0;
    memset(s, 0, sizeof(*s));
    now_string(today, sizeof(today)); today[10] = 0;
    for (i = 0; i < n; ++i) {
        const Record *r = &d->records[i];
        li = -1; sti = -1; ty = -1;
        for (j = 0; j < d->limit_count; ++j)
            if (strcmp(d->limits[j].item, r->item) == 0) { li = j; break; }
        for (j = 0; j < d->station_count; ++j)
            if (d->stations[j].id == r->station_id) { sti = j; break; }
        if (li >= 0) {
            for (ty = 0; ty < 3; ++ty)
                if (strcmp(d->limits[li].type, TYPE_KEYS[ty]) == 0) break;
            if (ty >= 3) ty = -1;
        }
        agg_add(&s->overall, r->value, r->alert);
        if (li >= 0) agg_add(&s->by_item[li], r->value, r->alert);
        if (sti >= 0) {
            agg_add(&s->by_station[sti], r->value, r->alert);
            if (r->id > RECENT7_FROM_ID) agg_add(&s->recent_station[sti], r->value, r->alert);
        }
        if (ty >= 0) agg_add(&s->by_type[ty], r->value, r->alert);
        if (r->alert) {
            s->alerts++;
            if (r->handled) s->handled++;
            s->levels[alert_level(alert_deviation(d, r)) - 1]++;
        }
        if (strncmp(r->datetime, today, 10) == 0) s->today++;
        if (strlen(r->datetime) >= 10) {
            for (di = 0; di < s->ndays; ++di)
                if (strncmp(s->day[di], r->datetime, 10) == 0) break;
            if (di == s->ndays && s->ndays < STAT_DAYS) {
                memcpy(s->day[s->ndays], r->datetime, 10);
                s->day[s->ndays][10] = 0;
                s->ndays++;
            }
            if (di < STAT_DAYS) {
                s->day_cnt[di]++;
                if (r->alert) s->day_alert[di]++;
            }
        }
    }
    /* 与原趋势图一致：按日期升序排序后取最后 14 天 */
    for (i = 1; i < s->ndays; ++i)
        for (j = 0; j < s->ndays - i; ++j)
            if (strcmp(s->day[j], s->day[j + 1]) > 0) {
                char td[11]; int tc;
                memcpy(td, s->day[j], 11);
                memcpy(s->day[j], s->day[j + 1], 11);
                memcpy(s->day[j + 1], td, 11);
                tc = s->day_cnt[j]; s->day_cnt[j] = s->day_cnt[j + 1]; s->day_cnt[j + 1] = tc;
                tc = s->day_alert[j]; s->day_alert[j] = s->day_alert[j + 1]; s->day_alert[j + 1] = tc;
            }
    s->total = n;
    s->sum = s->overall.sum;
    s->mean = n ? s->sum / n : 0;
    s->max = n ? s->overall.max : 0;
    for (i = 0; i < n; ++i) {
        double dv = d->records[i].value - s->mean;
        var += dv * dv;
    }
    s->stddev = n ? sqrt(var / n) : 0;
    s->valid = 1;
}
static const Stats *stats(void)
{
    if (!g_stats.valid) stats_rebuild();
    return &g_stats;
}

typedef struct { char *p; size_t len, cap; } RepBuf;

static void rep_appendf(RepBuf *b, const char *fmt, ...)
{
    va_list ap, ap2;
    int n;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n <= 0) { va_end(ap2); return; }
    if (b->len + (size_t)n + 1 > b->cap) {
        size_t nc = b->cap ? b->cap * 2 : 4096;
        while (nc < b->len + (size_t)n + 1) nc *= 2;
        b->p = (char *)realloc(b->p, nc);
        if (!b->p) { va_end(ap2); return; }
        b->cap = nc;
    }
    vsnprintf(b->p + b->len, b->cap - b->len, fmt, ap2);
    va_end(ap2);
    b->len += (size_t)n;
}

/* 生成报表文本（UTF-8，供预览与保存共用） */
static char *build_report_text(void)
{
    RepBuf b = { NULL, 0, 0 };
    int i, j, alerts, handled; char now[TIME_LEN];
    now_string(now, sizeof(now));
    alerts = count_alerts(&g_data, &handled);
    rep_appendf(&b, "环境监测数据统计报表\n生成时间：%s\n========================================\n", now);
    rep_appendf(&b, "站点数：%d\n记录数：%d\n预警数：%d（已处理 %d）\n\n[监测站点]\n",
                g_data.station_count, g_data.record_count, alerts, handled);
    for (i = 0; i < g_data.station_count; ++i) {
        rep_appendf(&b, "%d. %s\n", g_data.stations[i].id, g_data.stations[i].name);
        rep_appendf(&b, "    所在位置：%s\n", g_data.stations[i].location);
        rep_appendf(&b, "    类型：%s\n", g_data.stations[i].type);
    }
    rep_appendf(&b, "\n[总体统计]\n");
    if (g_data.record_count > 0) {
        double sum = 0, lo = 0, hi = 0;
        for (i = 0; i < g_data.record_count; ++i) {
            double v = g_data.records[i].value;
            if (i == 0) lo = hi = v; else { if (v < lo) lo = v; if (v > hi) hi = v; }
            sum += v;
        }
        rep_appendf(&b, "  平均：%.6g\n", sum/g_data.record_count);
        rep_appendf(&b, "  最小：%.6g\n", lo);
        rep_appendf(&b, "  最大：%.6g\n", hi);
        rep_appendf(&b, "  超标率：%.2f%%\n", alerts*100.0/g_data.record_count);
    }
    rep_appendf(&b, "\n[分项目统计]\n");
    for (j = 0; j < g_data.limit_count; ++j) {
        int cnt = 0, al = 0; double sum = 0, mn = 0, mx = 0;
        for (i = 0; i < g_data.record_count; ++i)
            if (strcmp(g_data.records[i].item, g_data.limits[j].item) == 0) {
                double v = g_data.records[i].value;
                if (cnt == 0) mn = mx = v;
                else { if (v < mn) mn = v; if (v > mx) mx = v; }
                sum += v; cnt++; if (g_data.records[i].alert) al++;
            }
        if (cnt > 0) {
            rep_appendf(&b, "项目：%s\n", g_data.limits[j].item);
            rep_appendf(&b, "    条数：%d\n", cnt);
            rep_appendf(&b, "    平均：%.6g\n", sum/cnt);
            rep_appendf(&b, "    最小：%.6g\n", mn);
            rep_appendf(&b, "    最大：%.6g\n", mx);
            rep_appendf(&b, "    超标：%d\n", al);
            rep_appendf(&b, "    阈值：%.6g %s\n", g_data.limits[j].limit, g_data.limits[j].unit);
        }
    }
    rep_appendf(&b, "\n[超标预警明细]\n");
    for (i = 0; i < g_data.record_count; ++i) {
        const Record *r = &g_data.records[i];
        if (r->alert) {
            rep_appendf(&b, "记录 %d\n", r->id);
            rep_appendf(&b, "    站点：%s\n", station_name(&g_data, r->station_id));
            rep_appendf(&b, "    项目：%s\n", r->item);
            rep_appendf(&b, "    数值：%.6g %s\n", r->value, r->unit);
            rep_appendf(&b, "    时间：%s\n", r->datetime);
            rep_appendf(&b, "    处理状态：%s\n", r->handled ? "已处理" : "待处理");
        }
    }
    if (!b.p) b.p = (char *)malloc(1);
    if (b.p) b.p[b.len] = 0;
    return b.p;
}

/* 以 UTF-8 BOM 写入指定路径，保证记事本正确识别中文 */
static int write_report_file(const wchar_t *path, const char *text)
{
    FILE *fp;
    static const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
    if (!path || !text) return 0;
    fp = _wfopen(path, L"wb");
    if (!fp) return 0;
    fwrite(bom, 1, 3, fp);
    fwrite(text, 1, strlen(text), fp);
    fclose(fp);
    return 1;
}

static void generate_report(void)
{
    char *text = build_report_text();
    if (!text || !write_report_file(L"env_report.txt", text))
        MessageBoxW(NULL, L"无法生成报表文件", L"报表中心", MB_ICONERROR);
    free(text);
}

static void export_csv(void)
{
    FILE *fp; int i;
    if (!(fp = fopen(F_CSV, "w"))) {
        MessageBoxW(NULL, L"无法创建 CSV 文件", L"导出", MB_ICONERROR); return;
    }
    fprintf(fp, "编号,站点,项目,数值,单位,时间,状态,预警处理\n");
    for (i = 0; i < g_data.record_count; ++i) {
        const Record *r = &g_data.records[i];
        fprintf(fp, "%d,%s,%s,%.6g,%s,%s,%s,%s\n", r->id,
                station_name(&g_data, r->station_id), r->item, r->value, r->unit,
                r->datetime, r->alert ? "超标" : "正常",
                r->alert ? (r->handled ? "已处理" : "待处理") : "-");
    }
    fclose(fp);
}

/* ---------------- 临时字符串池 ----------------
 * 明细表一次渲染要生成上万个短字符串，逐格 malloc/free 开销大。
 * 这里用一组内存块集中存放，切换视图时只需把写指针归零。
 * 分块而非 realloc：同一次渲染内已取出的字符串指针始终保持有效。 */
#define POOL_BLOCK 16384
typedef struct PoolBlock {
    struct PoolBlock *next;
    size_t cap, used;
    wchar_t *data;
} PoolBlock;
static PoolBlock *g_pool_head = NULL, *g_pool_tail = NULL, *g_pool_cur = NULL;

static void pool_reset(void)
{
    PoolBlock *b;
    for (b = g_pool_head; b; b = b->next) b->used = 0;
    g_pool_cur = g_pool_head;
}
static PoolBlock *pool_new_block(size_t cap)
{
    PoolBlock *b = (PoolBlock *)malloc(sizeof(PoolBlock));
    if (!b) return NULL;
    b->data = (wchar_t *)malloc(cap * sizeof(wchar_t));
    if (!b->data) { free(b); return NULL; }
    b->cap = cap; b->used = 0; b->next = NULL;
    if (g_pool_tail) g_pool_tail->next = b;
    else g_pool_head = b;
    g_pool_tail = b;
    return b;
}
static wchar_t *pool_take(wchar_t *s)
{
    size_t n = s ? wcslen(s) + 1 : 1;
    PoolBlock *b = g_pool_cur;
    wchar_t *out;
    while (b && b->used + n > b->cap) b = b->next;
    if (!b) b = pool_new_block(n > POOL_BLOCK ? n : POOL_BLOCK);
    if (!b) return s ? s : L"";   /* 内存不足时沿用原串，避免空指针 */
    g_pool_cur = b;
    out = b->data + b->used;
    b->used += n;
    if (s) memcpy(out, s, n * sizeof(wchar_t));
    else out[0] = 0;
    free(s);
    return out;
}
#define T(s) pool_take(s)

/* ---------------- ListView ---------------- */

static void lv_col(int idx, const wchar_t *name, int width)
{
    LVCOLUMNW c; memset(&c, 0, sizeof(c));
    c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    c.cx = PX(width); c.pszText = (LPWSTR)name;
    SendMessageW(hList, LVM_INSERTCOLUMNW, (WPARAM)idx, (LPARAM)&c);
    if (!g_header_orig_proc) {
        HWND hHead = (HWND)SendMessageW(hList, LVM_GETHEADER, 0, 0);
        if (hHead) {
            SendMessageW(hHead, WM_SETFONT, (WPARAM)hFontBold, TRUE);
            g_header_orig_proc = (WNDPROC)SetWindowLongPtrW(hHead, GWLP_WNDPROC,
                                                            (LONG_PTR)HeaderProc);
        }
    }
}
static void lv_row(int idx, const wchar_t *const *cells, int n, int map)
{
    LVITEMW it; int i, pos;
    memset(&it, 0, sizeof(it));
    it.mask = LVCF_TEXT; it.iItem = idx; it.pszText = L"";
    pos = (int)SendMessageW(hList, LVM_INSERTITEMW, 0, (LPARAM)&it);
    for (i = 0; i < n; ++i) {
        memset(&it, 0, sizeof(it));
        it.mask = LVCF_TEXT; it.iItem = pos; it.iSubItem = i; it.pszText = (LPWSTR)cells[i];
        SendMessageW(hList, LVM_SETITEMTEXTW, (WPARAM)pos, (LPARAM)&it);
    }
    g_sel_map[pos] = map;
}
/* 统计汇总表的一行（直接读聚合缓存） */
static void lv_agg_row(int idx, const wchar_t *group, const wchar_t *name, const Agg *a)
{
    const wchar_t *cells[8];
    wchar_t *pct = (wchar_t *)malloc(sizeof(wchar_t) * 64);
    swprintf(pct, 64, L"%.2f%%", a->cnt ? a->alerts * 100.0 / a->cnt : 0.0);
    cells[0] = group; cells[1] = name;
    cells[2] = T(int_w(a->cnt));
    cells[3] = T(num_w(a->cnt ? a->sum / a->cnt : 0));
    cells[4] = T(num_w(a->min)); cells[5] = T(num_w(a->max));
    cells[6] = T(int_w(a->alerts)); cells[7] = T(pct);
    lv_row(idx, cells, 8, -1);
}

/* ---------------- 操作面板配置 ---------------- */

static void fill_combos(void)
{
    int i;
    SendMessageW(hCmb[0], CB_RESETCONTENT, 0, 0);
    SendMessageW(hCmb[0], CB_ADDSTRING, 0, (LPARAM)L"（全部站点）");
    for (i = 0; i < g_data.station_count; ++i) {
        wchar_t *w = u2w(g_data.stations[i].name);
        SendMessageW(hCmb[0], CB_ADDSTRING, 0, (LPARAM)w);
        free(w);
    }
    SendMessageW(hCmb[1], CB_RESETCONTENT, 0, 0);
    SendMessageW(hCmb[1], CB_ADDSTRING, 0, (LPARAM)L"（全部项目）");
    for (i = 0; i < g_data.limit_count; ++i) {
        wchar_t *w = u2w(g_data.limits[i].item);
        SendMessageW(hCmb[1], CB_ADDSTRING, 0, (LPARAM)w);
        free(w);
    }
    SendMessageW(hCmb[0], CB_SETCURSEL, 0, 0);
    SendMessageW(hCmb[1], CB_SETCURSEL, 0, 0);
}

static int view_has_panel(int view)
{
    return view == 1 || view == 2 || view == 3 || view == 5 || view == 6 || view == 7;
}

/* 表格类视图把明细表放大铺满内容区，图表类视图保留底部小表 */
static int big_table_view(void) { return view_has_panel(g_view); }
static void layout_list(void)
{
    int y = 550, h = 140;
    if (big_table_view()) {
        y = g_view == 5 ? 230 : 170;
        h = 700 - y - 10;
    }
    SetWindowPos(hList, NULL, PX(SIDE_W + 24) + g_offx, PX(y) + g_offy,
                 PX(912), PX(h), SWP_NOZORDER | SWP_NOACTIVATE);
}

/* 仅在切换页面时清空操作区输入文字 */
static void clear_panel_texts(void)
{
    int i;
    for (i = 0; i < 4; ++i) g_panel_buf[i][0] = 0;
    g_panel_sel[0] = g_panel_sel[1] = 0;
    g_query_item[0] = 0;
    for (i = 0; i < 3; ++i) set_text(hEdt[i], L"");
    set_text(hTimeEdt, L"");
}

/* 各视图实际显示的操作按钮数量 */
static int action_count(void)
{
    switch (g_view) {
    case 1: case 3: case 5: case 6: return 3;
    case 2: return 2;
    case 7: return 4;
    default: return 0;
    }
}
/* 表格类视图的按钮统一右对齐到内容区右上角，避免遮挡卡片文字 */
static void layout_actions(void)
{
    int i, n = action_count();
    for (i = 0; i < 4; ++i) {
        int k = i < n ? i : (n > 0 ? n - 1 : 0);
        int x = big_table_view() ? CLIENT_W - 30 - (n - k) * 158 : SIDE_W + 30 + i * 176;
        int y = big_table_view() ? (g_view == 5 ? 182 : 100) : 500;
        SetWindowPos(hAct[i], NULL, PX(x) + g_offx, PX(y) + g_offy,
                     PX(big_table_view() ? 150 : 166), PX(32),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

static void configure_panel(int view)
{
    int i;
    /* 上方输入区常驻隐藏，只保留底部按钮行 */
    ShowWindow(hFrame, SW_HIDE);
    ShowWindow(hQuickBtn, view == 2 ? SW_SHOW : SW_HIDE);   /* 仅「监测数据录入」显示快速录入按钮 */
    for (i = 0; i < 4; ++i) ShowWindow(hAct[i], SW_HIDE);
    layout_actions();
    for (i = 0; i < 3; ++i) { ShowWindow(hLbl[i], SW_HIDE); ShowWindow(hEdt[i], SW_HIDE); }
    for (i = 0; i < 2; ++i) ShowWindow(hCmb[i], SW_HIDE);
    ShowWindow(hTimeLbl, SW_HIDE);
    ShowWindow(hTimeEdt, SW_HIDE);
    layout_list();
    if (!view_has_panel(view)) return;

    switch (view) {
    case 1: /* 监测站点管理 */
        set_text(hAct[0], L"＋ 新增站点"); set_text(hAct[1], L"编辑选中"); set_text(hAct[2], L"删除选中");
        for (i = 0; i < 3; ++i) ShowWindow(hAct[i], SW_SHOW);
        break;
    case 2: /* 监测数据录入 */
        set_text(hAct[0], L"保存并继续录入"); set_text(hAct[1], L"重置表单");
        ShowWindow(hAct[0], SW_SHOW); ShowWindow(hAct[1], SW_SHOW);
        /* 录入下拉不含"全部"项 */
        {
            int k;
            SendMessageW(hCmb[0], CB_RESETCONTENT, 0, 0);
            for (k = 0; k < g_data.station_count; ++k) {
                wchar_t *w = u2w(g_data.stations[k].name);
                SendMessageW(hCmb[0], CB_ADDSTRING, 0, (LPARAM)w);
                free(w);
            }
            SendMessageW(hCmb[1], CB_RESETCONTENT, 0, 0);
            for (k = 0; k < g_data.limit_count; ++k) {
                wchar_t *w = u2w(g_data.limits[k].item);
                SendMessageW(hCmb[1], CB_ADDSTRING, 0, (LPARAM)w);
                free(w);
            }
            SendMessageW(hCmb[0], CB_SETCURSEL, 0, 0);
            SendMessageW(hCmb[1], CB_SETCURSEL, 0, 0);
        }
        break;
    case 3: /* 数据查询与明细 */
        set_text(hAct[0], L"组合筛选"); set_text(hAct[1], L"重置"); set_text(hAct[2], L"导出 CSV");
        for (i = 0; i < 3; ++i) ShowWindow(hAct[i], SW_SHOW);
        fill_combos();
        break;
    case 5: /* 超标预警管理 */
        set_text(hAct[0], L"处置选中"); set_text(hAct[1], L"全部处置"); set_text(hAct[2], L"重新扫描");
        for (i = 0; i < 3; ++i) ShowWindow(hAct[i], SW_SHOW);
        break;
    case 6: /* 报表中心 */
        set_text(hAct[0], L"生成报表"); set_text(hAct[1], L"打印 / 保存"); set_text(hAct[2], L"导出 CSV");
        for (i = 0; i < 3; ++i) ShowWindow(hAct[i], SW_SHOW);
        break;
    case 7: /* 系统设置与数据管理 */
        set_text(hAct[0], L"修改上限"); set_text(hAct[1], L"新增因子");
        set_text(hAct[2], L"导入 / 重载"); set_text(hAct[3], L"恢复示例数据");
        for (i = 0; i < 4; ++i) ShowWindow(hAct[i], SW_SHOW);
        break;
    default:
        break;
    }
}

/* ---------------- 渲染 ---------------- */

static void render_view(void)
{
    static int last_painted_view = -1;
    int i, j, k, alerts, handled, row = 0;
    const wchar_t *cells[12];
    wchar_t stat[256], buf[256];
    HWND hwnd = GetParent(hNav[0]);

    /* 仅暂停列表重绘：逐条删列/插行时不会反复刷新，且不影响其它控件响应 */
    SendMessageW(hList, WM_SETREDRAW, FALSE, 0);

    pool_reset();
    SendMessageW(hList, LVM_DELETEALLITEMS, 0, 0);
    while (SendMessageW(hList, LVM_DELETECOLUMN, 0, 0)) { }

    alerts = stats()->alerts;
    handled = stats()->handled;
    set_text(hTitle, VIEW_TITLE[g_view]);
    set_text(hSub, VIEW_SUB[g_view]);
    swprintf(stat, 256, L"站点 %d  ·  记录 %d  ·  预警 %d（待处理 %d）  ·  本地数据已就绪",
             g_data.station_count, g_data.record_count, alerts, alerts - handled);
    set_text(hStatus, stat);
    swprintf(buf, 256, L"站点 %d  ·  记录 %d\r\n预警 %d  ·  本地存储",
             g_data.station_count, g_data.record_count, alerts);
    set_text(hSideFoot, buf);

    switch (g_view) {
    case 0: /* 总览驾驶舱：站点运行状态 */
        lv_col(0, L"站点", 190); lv_col(1, L"区域", 130);
        lv_col(2, L"近7日采样", 120); lv_col(3, L"达标率", 110);
        lv_col(4, L"超标", 80); lv_col(5, L"状态", 90);
        for (j = 0; j < g_data.station_count; ++j) {
            const Station *s = &g_data.stations[j];
            const Agg *a = &stats()->recent_station[j];
            wchar_t *b = (wchar_t *)malloc(sizeof(wchar_t) * 64);
            swprintf(b, 64, L"%.1f%%", a->cnt ? (a->cnt - a->alerts) * 100.0 / a->cnt : 0.0);
            cells[0] = T(u2w(s->name)); cells[1] = T(u2w(s->location));
            cells[2] = T(int_w(a->cnt)); cells[3] = T(b);
            cells[4] = T(int_w(a->alerts)); cells[5] = T(u2w(s->status));
            lv_row(row++, cells, 6, j);
        }
        break;
    case 1: /* 监测站点台账 */
        lv_col(0, L"编号", 70); lv_col(1, L"站点名称", 140); lv_col(2, L"区域", 90);
        lv_col(3, L"类型", 60); lv_col(4, L"监测因子", 230); lv_col(5, L"负责人", 70);
        lv_col(6, L"在线率", 75); lv_col(7, L"状态", 65); lv_col(8, L"操作", 90);
        for (i = 0; i < g_data.station_count; ++i) {
            const Station *s = &g_data.stations[i];
            wchar_t *b = (wchar_t *)malloc(sizeof(wchar_t) * 64);
            swprintf(b, 64, L"%.1f%%", s->online);
            cells[0] = T(u2w(s->code)); cells[1] = T(u2w(s->name));
            cells[2] = T(u2w(s->location)); cells[3] = T(u2w(s->type));
            cells[4] = T(u2w(s->factors)); cells[5] = T(u2w(s->owner));
            cells[6] = T(b); cells[7] = T(u2w(s->status)); cells[8] = L"编辑  删除";
            lv_row(row++, cells, 9, i);
        }
        break;
    case 2: /* 数据录入：最近录入 */
        lv_col(0, L"时间", 130); lv_col(1, L"站点", 210); lv_col(2, L"因子", 190);
        lv_col(3, L"实测值", 170); lv_col(4, L"判定", 110);
        for (i = g_data.record_count - 1, k = 0; i >= 0 && k < 12; --i, ++k) {
            const Record *r = &g_data.records[i];
            wchar_t *b = (wchar_t *)malloc(sizeof(wchar_t) * 64);
            wchar_t *un = u2w(r->unit);
            swprintf(b, 64, L"%.2f %ls", r->value, un ? un : L"");
            free(un);
            cells[0] = T(u2w(r->datetime + 5));
            cells[1] = T(u2w(station_name(&g_data, r->station_id)));
            cells[2] = T(u2w(r->item)); cells[3] = T(b);
            cells[4] = r->alert ? L"超标" : L"达标";
            lv_row(row++, cells, 5, i);
        }
        break;
    case 3: /* 数据查询与明细 */
        lv_col(0, L"监测时间", 150); lv_col(1, L"站点", 145); lv_col(2, L"类型", 65);
        lv_col(3, L"监测因子", 135); lv_col(4, L"实测值", 85); lv_col(5, L"单位", 75);
        lv_col(6, L"标准限值", 145); lv_col(7, L"判定", 65); lv_col(8, L"质控", 65);
        lv_col(9, L"备注", 75); lv_col(10, L"操作", 85);
        {
            int si = g_filter_on ? (int)SendMessageW(hCmb[0], CB_GETCURSEL, 0, 0) : 0;
            char date[TIME_LEN];
            if (g_filter_on) { get_edit(hEdt[2], date, sizeof(date)); clean_field(date); }
            else date[0] = 0;
            for (i = 0; i < g_data.record_count; ++i) {
                const Record *r = &g_data.records[i];
                const Station *st = find_station(&g_data, r->station_id);
                const Threshold *t = find_limit(&g_data, r->item);
                if (si > 0 && r->station_id != g_data.stations[si - 1].id) continue;
                if (g_query_item[0] && strcmp(r->item, g_query_item) != 0) continue;
                if (date[0] && strncmp(r->datetime, date, strlen(date)) != 0) continue;
                cells[0] = T(u2w(r->datetime));
                cells[1] = T(u2w(station_name(&g_data, r->station_id)));
                cells[2] = T(u2w(st ? st->type : "-"));
                cells[3] = T(u2w(r->item));
                cells[4] = T(num_w(r->value));
                cells[5] = T(u2w(r->unit));
                cells[6] = t ? T(limit_text(t)) : L"-";
                cells[7] = r->alert ? L"超标" : L"达标";
                cells[8] = L"有效"; cells[9] = L"—"; cells[10] = L"编辑  删除";
                lv_row(row++, cells, 11, i);
            }
        }
        break;
    case 4: /* 统计分析 */
        lv_col(0, L"分组", 90); lv_col(1, L"名称", 200); lv_col(2, L"条数", 80);
        lv_col(3, L"平均值", 130); lv_col(4, L"最小值", 120);
        lv_col(5, L"最大值", 120); lv_col(6, L"超标数", 90); lv_col(7, L"超标率", 90);
        if (stats()->total > 0)
            lv_agg_row(row++, L"总体", L"全部记录", &stats()->overall);
        for (j = 0; j < g_data.limit_count; ++j)
            if (stats()->by_item[j].cnt > 0)
                lv_agg_row(row++, L"按项目", T(u2w(g_data.limits[j].item)), &stats()->by_item[j]);
        for (j = 0; j < g_data.station_count; ++j)
            if (stats()->by_station[j].cnt > 0)
                lv_agg_row(row++, L"按站点", T(u2w(g_data.stations[j].name)), &stats()->by_station[j]);
        break;
    case 5: /* 超标预警管理 */
        lv_col(0, L"预警时间", 135); lv_col(1, L"站点", 145); lv_col(2, L"因子", 125);
        lv_col(3, L"实测值", 100); lv_col(4, L"标准限值", 125);
        lv_col(5, L"超标幅度", 90); lv_col(6, L"级别", 65);
        lv_col(7, L"处置状态", 80); lv_col(8, L"处置人", 70); lv_col(9, L"操作", 75);
        for (i = g_data.record_count - 1; i >= 0; --i) {
            const Record *r = &g_data.records[i];
            const Station *st = find_station(&g_data, r->station_id);
            const Threshold *t = find_limit(&g_data, r->item);
            double dev;
            wchar_t *b;
            if (!r->alert) continue;
            dev = alert_deviation(&g_data, r);
            b = (wchar_t *)malloc(sizeof(wchar_t) * 64);
            {
                wchar_t *un = u2w(r->unit);
                swprintf(b, 64, L"%.2f %ls", r->value, un ? un : L"");
                free(un);
            }
            cells[0] = T(u2w(r->datetime));
            cells[1] = T(u2w(station_name(&g_data, r->station_id)));
            cells[2] = T(u2w(r->item)); cells[3] = T(b);
            cells[4] = t ? T(limit_text(t)) : L"-";
            cells[5] = T(dev_text(dev));
            cells[6] = level_name(dev);
            cells[7] = r->handled ? L"已处理" : L"待处理";
            cells[8] = T(u2w(st ? st->owner : "—")); cells[9] = L"处置";
            lv_row(row++, cells, 10, i);
        }
        break;
    case 6: /* 报表中心：站点达标情况 */
        lv_col(0, L"站点", 190); lv_col(1, L"区域", 130); lv_col(2, L"采样条数", 120);
        lv_col(3, L"平均达标率", 130); lv_col(4, L"超标条数", 120); lv_col(5, L"状态", 100);
        for (j = 0; j < g_data.station_count; ++j) {
            const Station *s = &g_data.stations[j];
            int cnt = 0, al = 0;
            wchar_t *b = (wchar_t *)malloc(sizeof(wchar_t) * 64);
            for (i = 0; i < g_data.record_count; ++i)
                if (g_data.records[i].station_id == s->id) {
                    cnt++;
                    if (g_data.records[i].alert) al++;
                }
            swprintf(b, 64, L"%.1f%%", cnt ? (cnt - al) * 100.0 / cnt : 0.0);
            cells[0] = T(u2w(s->name)); cells[1] = T(u2w(s->location));
            cells[2] = T(int_w(cnt)); cells[3] = T(b);
            cells[4] = T(int_w(al)); cells[5] = T(u2w(s->status));
            lv_row(row++, cells, 6, j);
        }
        break;
    case 7: /* 阈值与限值配置 */
        lv_col(0, L"监测因子", 165); lv_col(1, L"类型", 70); lv_col(2, L"单位", 85);
        lv_col(3, L"下限≥", 85); lv_col(4, L"上限≤", 85); lv_col(5, L"标准说明", 360);
        for (i = 0; i < g_data.limit_count; ++i) {
            const Threshold *t = &g_data.limits[i];
            cells[0] = T(u2w(t->item)); cells[1] = T(u2w(t->type));
            cells[2] = T(u2w(t->unit));
            cells[3] = t->low > 0 ? T(num_w(t->low)) : L"—";
            cells[4] = t->limit >= 0 ? T(num_w(t->limit)) : L"—";
            cells[5] = T(u2w(t->note));
            lv_row(row++, cells, 6, i);
        }
        break;
    }
    (void)j; (void)k;
    configure_panel(g_view);

    /* 恢复列表重绘，异步刷新背景与导航高亮，不阻塞点击 */
    SendMessageW(hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hList, NULL, FALSE);
    InvalidateRect(hwnd, NULL, FALSE);
    if (last_painted_view >= 0 && last_painted_view != g_view)
        InvalidateRect(hNav[last_painted_view], NULL, FALSE);
    InvalidateRect(hNav[g_view], NULL, FALSE);
    last_painted_view = g_view;
}

/* ---------------- 动作处理 ---------------- */

static int selected_map(void)
{
    int sel = (int)SendMessageW(hList, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
    if (sel < 0 || sel >= MAX_RECORDS) return -999;
    return g_sel_map[sel];
}

static void show_report_preview(HWND parent, HINSTANCE hInst);

static void do_action(int idx)
{
    char a[NAME_LEN], b[LOC_LEN], c[NAME_LEN], d[TIME_LEN], vtxt[64];
    int si, ii, m;

    switch (g_view) {
    case 1: /* 站点管理 */
        get_edit(hEdt[0], a, sizeof(a)); get_edit(hEdt[1], b, sizeof(b)); get_edit(hEdt[2], c, sizeof(c));
        clean_field(a); clean_field(b); clean_field(c);
        if (idx == 0) {
            if (g_data.station_count >= MAX_STATIONS) { MessageBoxW(NULL, L"站点数量已达上限", L"提示", MB_ICONWARNING); return; }
            if (!a[0] || !b[0] || !c[0]) { MessageBoxW(NULL, L"请填写名称、位置和类型", L"提示", MB_ICONWARNING); return; }
            {
                Station *ns = &g_data.stations[g_data.station_count];
                memset(ns, 0, sizeof(*ns));
                strcpy(ns->name, a); strcpy(ns->location, b); strcpy(ns->type, c);
                ns->id = g_data.next_station_id++;
                sprintf(ns->code, "NEW-%02d", ns->id);
                strcpy(ns->factors, strstr(c, "水质") ? "pH、溶解氧 DO、化学需氧量 COD、氨氮"
                       : (strstr(c, "噪声") ? "等效声级 Leq" : "PM2.5、PM10、SO2、NO2、O3、CO"));
                strcpy(ns->owner, "—"); ns->online = 99.0; strcpy(ns->status, "在线");
            }
            g_data.station_count++;
            save_all(&g_data);
            MessageBoxW(NULL, L"新增站点成功", L"监测站点管理", MB_ICONINFORMATION);
            render_view();
        } else {
            int k;
            m = selected_map();
            if (m < 0 || m >= g_data.station_count) { MessageBoxW(NULL, L"请先在列表中选中一个站点", L"提示", MB_ICONWARNING); return; }
            if (idx == 1) {
                if (!a[0] || !b[0] || !c[0]) { MessageBoxW(NULL, L"请填写新的名称、位置和类型", L"提示", MB_ICONWARNING); return; }
                strcpy(g_data.stations[m].name, a);
                strcpy(g_data.stations[m].location, b);
                strcpy(g_data.stations[m].type, c);
                save_all(&g_data);
                MessageBoxW(NULL, L"站点信息已更新", L"监测站点管理", MB_ICONINFORMATION);
            } else if (idx == 2) {
                int id;
                if (MessageBoxW(NULL, L"确认删除该站点及其关联记录？", L"确认", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
                id = g_data.stations[m].id;
                { int keep = 0;
                  for (k = 0; k < g_data.record_count; ++k)
                      if (g_data.records[k].station_id != id) g_data.records[keep++] = g_data.records[k];
                  g_data.record_count = keep; }
                for (; m < g_data.station_count - 1; ++m) g_data.stations[m] = g_data.stations[m+1];
                g_data.station_count--;
                save_all(&g_data);
                MessageBoxW(NULL, L"已删除站点及其关联记录", L"监测站点管理", MB_ICONINFORMATION);
            }
            render_view();
        }
        return;

    case 2: /* 数据录入 */
        if (idx == 1) { clear_panel_texts(); render_view(); return; }
        if (idx != 0) return;
        si = (int)SendMessageW(hCmb[0], CB_GETCURSEL, 0, 0);
        ii = (int)SendMessageW(hCmb[1], CB_GETCURSEL, 0, 0);
        if (si < 0 || si >= g_data.station_count || ii < 0 || ii >= g_data.limit_count) {
            MessageBoxW(NULL, L"请选择站点和监测项目", L"提示", MB_ICONWARNING); return;
        }
        get_edit(hEdt[2], vtxt, sizeof(vtxt)); clean_field(vtxt);
        if (!vtxt[0]) { MessageBoxW(NULL, L"请输入监测数值", L"提示", MB_ICONWARNING); return; }
        if (g_data.record_count >= MAX_RECORDS) { MessageBoxW(NULL, L"记录已满", L"提示", MB_ICONWARNING); return; }
        get_edit(hTimeEdt, d, sizeof(d)); clean_field(d);
        {
            Record r; memset(&r, 0, sizeof(r));
            r.id = g_data.next_record_id++;
            r.station_id = g_data.stations[si].id;
            strcpy(r.item, g_data.limits[ii].item);
            strcpy(r.unit, g_data.limits[ii].unit);
            r.value = atof(vtxt);
            r.alert = compute_alert(&g_data, r.item, r.value);
            if (d[0]) { strncpy(r.datetime, d, TIME_LEN-1); r.datetime[TIME_LEN-1] = 0; }
            else now_string(r.datetime, sizeof(r.datetime));
            g_data.records[g_data.record_count++] = r;
            save_all(&g_data);
            MessageBoxW(NULL,
                r.alert ? L"录入成功！该数值已超标，自动生成预警" : L"录入成功！状态正常",
                L"监测数据录入", r.alert ? MB_ICONWARNING : MB_ICONINFORMATION);
        }
        render_view();
        return;

    case 3: /* 查询 */
        if (idx == 0) g_filter_on = 1;
        else if (idx == 1) { g_filter_on = 0; g_query_item[0] = 0;
                             SendMessageW(hCmb[0], CB_SETCURSEL, 0, 0);
                             SendMessageW(hCmb[1], CB_SETCURSEL, 0, 0); }
        else if (idx == 2) { export_csv(); MessageBoxW(NULL, L"明细已导出：env_data.csv", L"数据查询与明细", MB_ICONINFORMATION); }
        render_view();
        return;

    case 5: /* 预警 */
        if (idx == 0) {
            m = selected_map();
            if (m < 0 || m >= g_data.record_count || !g_data.records[m].alert) {
                MessageBoxW(NULL, L"请先在列表选中一条预警记录", L"提示", MB_ICONWARNING); return;
            }
            g_data.records[m].handled = 1;
            save_all(&g_data);
            MessageBoxW(NULL, L"已标记为已处理", L"超标预警管理", MB_ICONINFORMATION);
            render_view();
        } else if (idx == 1) {
            for (m = 0; m < g_data.record_count; ++m)
                if (g_data.records[m].alert) g_data.records[m].handled = 1;
            save_all(&g_data);
            MessageBoxW(NULL, L"全部预警已标记为已处理", L"超标预警管理", MB_ICONINFORMATION);
            render_view();
        } else if (idx == 2) {
            recompute_alerts(&g_data);
            save_all(&g_data);
            MessageBoxW(NULL, L"已按当前限值重新扫描全部记录", L"超标预警管理", MB_ICONINFORMATION);
            render_view();
        }
        return;

    case 6: /* 报表 */
        if (idx == 0) {
            HWND main = GetParent(hList);
            show_report_preview(main, (HINSTANCE)GetWindowLongPtrW(main, GWLP_HINSTANCE));
        } else if (idx == 1) {
            generate_report();
            ShellExecuteW(NULL, L"open", L"notepad.exe", L"env_report.txt", NULL, SW_SHOWNORMAL);
        } else if (idx == 2) {
            export_csv();
            MessageBoxW(NULL, L"明细已导出：env_data.csv", L"报表中心", MB_ICONINFORMATION);
        }
        render_view();
        return;

    case 7: /* 设置 */
        if (idx == 0 || idx == 1) {
            double lim; int found = -1;
            get_edit(hEdt[0], a, sizeof(a)); clean_field(a);
            get_edit(hEdt[1], vtxt, sizeof(vtxt)); clean_field(vtxt);
            get_edit(hEdt[2], c, sizeof(c)); clean_field(c);
            if (!a[0] || !vtxt[0]) { MessageBoxW(NULL, L"请填写项目和阈值", L"提示", MB_ICONWARNING); return; }
            lim = atof(vtxt);
            for (m = 0; m < g_data.limit_count; ++m)
                if (strcmp(g_data.limits[m].item, a) == 0) { found = m; break; }
            if (idx == 0) {
                if (found < 0) { MessageBoxW(NULL, L"未找到该项目（注意名称完全一致）", L"提示", MB_ICONWARNING); return; }
                g_data.limits[found].limit = lim;
                if (c[0]) strcpy(g_data.limits[found].unit, c);
            } else {
                if (g_data.limit_count >= MAX_ITEMS) { MessageBoxW(NULL, L"项目数已达上限", L"提示", MB_ICONWARNING); return; }
                if (found >= 0) { MessageBoxW(NULL, L"该项目已存在，请用「更新阈值」", L"提示", MB_ICONWARNING); return; }
                Threshold *nt = &g_data.limits[g_data.limit_count];
                memset(nt, 0, sizeof(*nt));
                snprintf(nt->item, NAME_LEN, "%s", a);
                nt->limit = lim;
                snprintf(nt->unit, UNIT_LEN, "%.23s", c[0] ? c : "-");
                strcpy(nt->type, "空气");
                strcpy(nt->note, "自定义监测因子");
                g_data.limit_count++;
            }
            recompute_alerts(&g_data);
            save_all(&g_data);
            MessageBoxW(NULL, L"设置已保存，预警已重新计算", L"系统设置与数据管理", MB_ICONINFORMATION);
            render_view();
        } else if (idx == 2) {
            load_all(&g_data);
            save_all(&g_data);
            MessageBoxW(NULL, L"已从本地文件重新加载数据", L"系统设置", MB_ICONINFORMATION);
            render_view();
        } else if (idx == 3) {
            if (MessageBoxW(NULL, L"确认恢复 8 张界面图对应的示例数据（8 站点 / 960 记录 / 11 因子）？",
                             L"确认", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
            init_defaults(&g_data);
            save_all(&g_data);
            MessageBoxW(NULL, L"示例数据已恢复", L"系统设置与数据管理", MB_ICONINFORMATION);
            render_view();
        }
        return;

    default:
        (void)b; (void)c; (void)d; (void)vtxt; (void)si; (void)ii;
        return;
    }
}

/* ---------------- 录入弹窗（模态对话框） ---------------- */

static HWND make_ctrl(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style,
                      int x, int y, int w, int h, int id, HFONT font);

static LRESULT CALLBACK ModalProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_DLG_CANCEL) { g_modal_done = 2; DestroyWindow(hwnd); return 0; }
        if (id == ID_DLG_OK) {
            char vtxt[64], tm[TIME_LEN];
            int si, ii;
            Record r;
            wchar_t msgbox[256];
            si = (int)SendMessageW(g_dlg[0], CB_GETCURSEL, 0, 0);
            ii = (int)SendMessageW(g_dlg[1], CB_GETCURSEL, 0, 0);
            if (si < 0 || si >= g_data.station_count || ii < 0 || ii >= g_data.limit_count) {
                MessageBoxW(hwnd, L"请选择站点和监测项目", L"提示", MB_ICONWARNING); return 0;
            }
            get_edit(g_dlg[2], vtxt, sizeof(vtxt)); clean_field(vtxt);
            if (!vtxt[0]) { MessageBoxW(hwnd, L"请输入监测数值", L"提示", MB_ICONWARNING); return 0; }
            if (g_data.record_count >= MAX_RECORDS) {
                MessageBoxW(hwnd, L"记录已满", L"提示", MB_ICONWARNING); return 0;
            }
            get_edit(g_dlg[3], tm, sizeof(tm)); clean_field(tm);
            memset(&r, 0, sizeof(r));
            r.id = g_data.next_record_id++;
            r.station_id = g_data.stations[si].id;
            strcpy(r.item, g_data.limits[ii].item);
            strcpy(r.unit, g_data.limits[ii].unit);
            r.value = atof(vtxt);
            r.alert = compute_alert(&g_data, r.item, r.value);
            if (tm[0]) { strncpy(r.datetime, tm, TIME_LEN-1); r.datetime[TIME_LEN-1] = 0; }
            else now_string(r.datetime, sizeof(r.datetime));
            g_data.records[g_data.record_count++] = r;
            save_all(&g_data);
            render_view();
            {
                wchar_t *it = u2w(r.item), *un = u2w(r.unit);
                swprintf(msgbox, 256, L"录入成功！记录编号 %d\n项目：%ls\n数值：%.6g %ls\n状态：%ls",
                         r.id, it, r.value, un,
                         r.alert ? L"超标，已生成预警" : L"正常");
                free(it); free(un);
            }
            MessageBoxW(hwnd, msgbox, L"录入监测数据", MB_ICONINFORMATION);
            g_modal_done = 1;
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }
    case WM_DRAWITEM:
        if (((LPDRAWITEMSTRUCT)lp)->CtlType == ODT_BUTTON) {
            paint_button((LPDRAWITEMSTRUCT)lp);
            return TRUE;
        }
        return 0;
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp, C_TXT);
        SetBkColor((HDC)wp, C_CARD);
        return (LRESULT)hBrushCard;
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, C_TXT);
        SetBkColor((HDC)wp, C_CARD);
        return (LRESULT)hBrushCard;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        RECT r, card; int i;
        GetClientRect(hwnd, &r);
        FillRect(dc, &r, hBrushBg);
        SetRect(&r, 0, 0, PX(430), PX(4));
        draw_gradient_rect(dc, &r, C_BLUE, RGB(6, 182, 212), 0);
        SetRect(&card, PX(10), PX(10), PX(420), PX(290));
        fill_round(dc, &card, 12, hBrushCard, hPenLine);
        for (i = 0; i < 4; ++i) draw_input_border(dc, hwnd, g_dlg[i]);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CLOSE:
        g_modal_done = 2;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (g_modal_done == 0) g_modal_done = 2;
        g_modal = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void show_entry_modal(HWND parent, HINSTANCE hInst)
{
    WNDCLASSW wc; RECT pr; MSG msg; int i, x, y;
    static const wchar_t *labels[4] = { L"监测站点:", L"监测项目:", L"监测数值:", L"时间(可留空):" };

    if (g_modal) { SetForegroundWindow(g_modal); return; }
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = ModalProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"EnvEntryModal";
    RegisterClassW(&wc);

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - PX(430)) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - PX(300)) / 2;
    g_modal = CreateWindowW(L"EnvEntryModal", L"录入监测数据",
                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                            x, y, PX(430), PX(300), parent, NULL, hInst, NULL);
    if (!g_modal) return;

    for (i = 0; i < 4; ++i)
        make_ctrl(g_modal, L"STATIC", labels[i], SS_LEFT, 24, 24 + i * 44, 110, 24, 4200 + i, hFont);
    for (i = 0; i < 2; ++i)
        g_dlg[i] = make_ctrl(g_modal, L"COMBOBOX", NULL,
                            CBS_DROPDOWNLIST | WS_VSCROLL,
                            140, 20 + i * 44, 250, 170, ID_DLG_STATION + i, hFont);
    for (i = 0; i < 2; ++i)
        g_dlg[i + 2] = make_ctrl(g_modal, L"EDIT", L"", ES_AUTOHSCROLL,
                                 140, 20 + (i + 2) * 44, 250, 26, ID_DLG_VALUE + i, hFont);
    {
        int k;
        SendMessageW(g_dlg[0], CB_RESETCONTENT, 0, 0);
        for (k = 0; k < g_data.station_count; ++k) {
            wchar_t *w = u2w(g_data.stations[k].name);
            SendMessageW(g_dlg[0], CB_ADDSTRING, 0, (LPARAM)w); free(w);
        }
        SendMessageW(g_dlg[1], CB_RESETCONTENT, 0, 0);
        for (k = 0; k < g_data.limit_count; ++k) {
            wchar_t *w = u2w(g_data.limits[k].item);
            SendMessageW(g_dlg[1], CB_ADDSTRING, 0, (LPARAM)w); free(w);
        }
        SendMessageW(g_dlg[0], CB_SETCURSEL, 0, 0);
        SendMessageW(g_dlg[1], CB_SETCURSEL, 0, 0);
    }
    g_dlg[4] = make_ctrl(g_modal, L"BUTTON", L"保存", BS_OWNERDRAW,
                         140, 208, 110, 32, ID_DLG_OK, hFontBold);
    g_dlg[5] = make_ctrl(g_modal, L"BUTTON", L"取消", BS_OWNERDRAW,
                         268, 208, 110, 32, ID_DLG_CANCEL, hFont);

    EnableWindow(parent, FALSE);
    ShowWindow(g_modal, SW_SHOWNORMAL);
    UpdateWindow(g_modal);
    g_modal_done = 0;
    while (g_modal_done == 0 && GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
}

/* ---------------- 操作区页面（点击底部按钮弹出） ---------------- */

typedef struct { const wchar_t *label; int kind; int slot; } PanelField;
/* kind: 0 = 输入框, 1 = 下拉框; slot: 对应隐藏主界面控件下标 */
static const PanelField F_STATION[3] = { { L"名称:", 0, 0 }, { L"位置:", 0, 1 }, { L"类型:", 0, 2 } };
static const PanelField F_ENTRY[4]   = { { L"站点:", 1, 0 }, { L"项目:", 1, 1 },
                                         { L"数值:", 0, 2 }, { L"时间(可留空):", 0, 3 } };
static const PanelField F_QUERY[3]   = { { L"站点:", 1, 0 }, { L"项目:", 1, 1 },
                                         { L"日期前缀:", 0, 2 } };
static const PanelField F_LIMIT[3]   = { { L"项目:", 0, 0 }, { L"阈值:", 0, 1 }, { L"单位:", 0, 2 } };

static const PanelField *g_fields = NULL;
static int  g_field_count = 0;
static int  g_action_idx = 0;
static HWND g_field_ctrl[4];

/* 只列出该站点实际有监测记录的监测项目 */
static void fill_item_combo(HWND cmb, int si)
{
    int j, k, has, added, pass;
    for (pass = 0; pass < 2; ++pass) {
        SendMessageW(cmb, CB_RESETCONTENT, 0, 0);
        SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)L"（全部项目）");
        added = 0;
        for (j = 0; j < g_data.limit_count; ++j) {
            has = 0;
            for (k = 0; k < g_data.record_count; ++k) {
                if (strcmp(g_data.records[k].item, g_data.limits[j].item) != 0) continue;
                if (si > 0 && si - 1 < g_data.station_count &&
                    g_data.records[k].station_id != g_data.stations[si - 1].id) continue;
                has = 1;
                break;
            }
            if (has) {
                wchar_t *w = u2w(g_data.limits[j].item);
                SendMessageW(cmb, CB_ADDSTRING, 0, (LPARAM)w);
                free(w);
                added++;
            }
        }
        if (added > 0 || si == 0) break;
        si = 0;   /* 该站点没有匹配项目时回退到全部项目 */
    }
    SendMessageW(cmb, CB_SETCURSEL, 0, 0);
}

static LRESULT CALLBACK PanelProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 4520 && HIWORD(wp) == CBN_SELCHANGE && g_view == 3 && g_field_count >= 2) {
            int s = (int)SendMessageW(g_field_ctrl[0], CB_GETCURSEL, 0, 0);
            fill_item_combo(g_field_ctrl[1], s < 0 ? 0 : s);
            g_panel_sel[1] = 0;
            return 0;
        }
        if (id == ID_PANEL_OK || id == IDOK) {
            int i;
            for (i = 0; i < g_field_count; ++i) {
                int slot = g_fields[i].slot;
                if (g_fields[i].kind == 0) {
                    GetWindowTextW(g_field_ctrl[i], g_panel_buf[slot], NAME_LEN);
                    g_panel_buf[slot][NAME_LEN - 1] = 0;
                    set_text(slot < 3 ? hEdt[slot] : hTimeEdt, g_panel_buf[slot]);
                } else {
                    int s = (int)SendMessageW(g_field_ctrl[i], CB_GETCURSEL, 0, 0);
                    if (s < 0) s = 0;
                    g_panel_sel[slot] = s;
                    SendMessageW(hCmb[slot], CB_SETCURSEL, (WPARAM)s, 0);
                    if (g_view == 3 && slot == 1) {
                        wchar_t item[NAME_LEN]; char *u;
                        item[0] = 0;
                        if (s > 0) SendMessageW(g_field_ctrl[i], CB_GETLBTEXT, (WPARAM)s, (LPARAM)item);
                        u = w2u(item);
                        if (u) { strncpy(g_query_item, u, NAME_LEN - 1); g_query_item[NAME_LEN - 1] = 0; free(u); }
                    }
                }
            }
            do_action(g_action_idx);
            EnableWindow(GetParent(hList), FALSE);
            g_panel_done = 1;
            DestroyWindow(hwnd);
            return 0;
        }
        if (id == ID_PANEL_CANCEL || id == IDCANCEL) { g_panel_done = 2; DestroyWindow(hwnd); return 0; }
        return 0;
    }
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        RECT r, card; int i;
        GetClientRect(hwnd, &r);
        FillRect(dc, &r, hBrushBg);
        SetRect(&r, 0, 0, PX(430), PX(4));
        draw_gradient_rect(dc, &r, C_BLUE, RGB(6, 182, 212), 0);
        SetRect(&card, PX(10), PX(10), PX(420), r.bottom - PX(10));
        fill_round(dc, &card, 12, hBrushCard, hPenLine);
        SetRect(&r, PX(22), PX(24), PX(27), PX(50));
        { HBRUSH b = CreateSolidBrush(C_ACCENT); FillRect(dc, &r, b); DeleteObject(b); }
        for (i = 0; i < g_field_count; ++i) draw_input_border(dc, hwnd, g_field_ctrl[i]);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        if (((LPDRAWITEMSTRUCT)lp)->CtlType == ODT_BUTTON) {
            paint_button((LPDRAWITEMSTRUCT)lp);
            return TRUE;
        }
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetTextColor(dc, GetDlgCtrlID((HWND)lp) == 4540 ? C_TXT : C_MUTE);
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, C_TXT);
        SetBkColor((HDC)wp, C_CARD);
        return (LRESULT)hBrushCard;
    case WM_CLOSE:
        g_panel_done = 2;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_panel = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void show_action_panel(HWND parent, int idx)
{
    WNDCLASSW wc; MSG msg; RECT pr;
    int i, x, y, h;
    HINSTANCE hInst;

    g_action_idx = idx;
    g_fields = NULL; g_field_count = 0;
    if (g_view == 1 && (idx == 0 || idx == 1)) { g_fields = F_STATION; g_field_count = 3; }
    else if (g_view == 2 && idx == 0) { g_fields = F_ENTRY; g_field_count = 4; }
    else if (g_view == 3 && idx == 0) { g_fields = F_QUERY; g_field_count = 3; }
    else if (g_view == 7 && (idx == 0 || idx == 1)) { g_fields = F_LIMIT; g_field_count = 3; }
    if (!g_field_count) { do_action(idx); return; }
    if (g_panel) { SetForegroundWindow(g_panel); return; }

    h = 130 + g_field_count * 48 + 80;
    hInst = (HINSTANCE)GetWindowLongPtrW(parent, GWLP_HINSTANCE);
    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = PanelProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"EnvActionPanel";
    RegisterClassW(&wc);

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - PX(430)) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - PX(h)) / 2;
    g_panel = CreateWindowW(L"EnvActionPanel", L"操作区",
                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                            x, y, PX(430), PX(h), parent, NULL, hInst, NULL);
    if (!g_panel) return;

    make_ctrl(g_panel, L"STATIC", L"操作区", SS_LEFT, 40, 20, 300, 28, 4540, hFontBold);
    for (i = 0; i < g_field_count; ++i) {
        int slot = g_fields[i].slot;
        make_ctrl(g_panel, L"STATIC", g_fields[i].label, SS_LEFT,
                  40, 74 + i * 48, 96, 24, 4530 + i, hFont);
        if (g_fields[i].kind == 0) {
            g_field_ctrl[i] = make_ctrl(g_panel, L"EDIT", L"", ES_AUTOHSCROLL,
                                        140, 70 + i * 48, 250, 28, 4520 + i, hFont);
            set_text(g_field_ctrl[i], g_panel_buf[slot]);
        } else {
            int k, cnt;
            wchar_t *w;
            g_field_ctrl[i] = make_ctrl(g_panel, L"COMBOBOX", NULL,
                                        CBS_DROPDOWNLIST | WS_VSCROLL,
                                        140, 70 + i * 48, 250, 170, 4520 + i, hFont);
            if (g_view == 3 && slot == 0) {
                SendMessageW(g_field_ctrl[i], CB_ADDSTRING, 0, (LPARAM)L"（全部站点）");
                for (k = 0; k < g_data.station_count; ++k) {
                    w = u2w(g_data.stations[k].name);
                    SendMessageW(g_field_ctrl[i], CB_ADDSTRING, 0, (LPARAM)w); free(w);
                }
            } else if (g_view == 3 && slot == 1) {
                fill_item_combo(g_field_ctrl[i], 0);
            } else if (slot == 0) {
                for (k = 0; k < g_data.station_count; ++k) {
                    w = u2w(g_data.stations[k].name);
                    SendMessageW(g_field_ctrl[i], CB_ADDSTRING, 0, (LPARAM)w); free(w);
                }
            } else {
                for (k = 0; k < g_data.limit_count; ++k) {
                    w = u2w(g_data.limits[k].item);
                    SendMessageW(g_field_ctrl[i], CB_ADDSTRING, 0, (LPARAM)w); free(w);
                }
            }
            if (g_view != 3) {
                cnt = (int)SendMessageW(g_field_ctrl[i], CB_GETCOUNT, 0, 0);
                if (g_panel_sel[slot] >= cnt) g_panel_sel[slot] = cnt - 1;
                if (g_panel_sel[slot] < 0) g_panel_sel[slot] = 0;
                SendMessageW(g_field_ctrl[i], CB_SETCURSEL, (WPARAM)g_panel_sel[slot], 0);
            }
        }
    }
    if (g_view == 3 && g_field_count >= 2) {
        int s0, s1, si = 0, cnt;
        cnt = (int)SendMessageW(g_field_ctrl[0], CB_GETCOUNT, 0, 0);
        s0 = g_panel_sel[0];
        if (s0 >= cnt) s0 = cnt - 1;
        if (s0 < 0) s0 = 0;
        g_panel_sel[0] = s0;
        SendMessageW(g_field_ctrl[0], CB_SETCURSEL, (WPARAM)s0, 0);
        si = s0;
        fill_item_combo(g_field_ctrl[1], si);
        cnt = (int)SendMessageW(g_field_ctrl[1], CB_GETCOUNT, 0, 0);
        s1 = g_panel_sel[1];
        if (s1 >= cnt) s1 = cnt - 1;
        if (s1 < 0) s1 = 0;
        g_panel_sel[1] = s1;
        SendMessageW(g_field_ctrl[1], CB_SETCURSEL, (WPARAM)s1, 0);
    }
    make_ctrl(g_panel, L"BUTTON", L"确  定", BS_OWNERDRAW,
              150, h - 70, 110, 34, ID_PANEL_OK, hFontBold);
    make_ctrl(g_panel, L"BUTTON", L"取  消", BS_OWNERDRAW,
              270, h - 70, 110, 34, ID_PANEL_CANCEL, hFont);

    EnableWindow(parent, FALSE);
    ShowWindow(g_panel, SW_SHOWNORMAL);
    UpdateWindow(g_panel);
    g_panel_done = 0;
    while (g_panel_done == 0 && GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(g_panel, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
}

/* ---------------- 登录窗口 ---------------- */

/* 读取已保存的账号密码（UTF-8，格式：账号|密码） */
static void load_saved_login(wchar_t *user, size_t ucap, wchar_t *pass, size_t pcap, int *remember)
{
    FILE *fp;
    char line[512], *sep;
    wchar_t *u, *p;
    user[0] = pass[0] = 0;
    *remember = 0;
    if (!(fp = fopen(F_LOGIN, "r"))) return;
    if (fgets(line, sizeof(line), fp)) {
        strip_newline(line);
        sep = strchr(line, '|');
        if (sep) {
            *sep = 0;
            u = u2w(line);
            p = u2w(sep + 1);
            if (u && p) {
                wcsncpy(user, u, ucap - 1); user[ucap - 1] = 0;
                wcsncpy(pass, p, pcap - 1); pass[pcap - 1] = 0;
                *remember = 1;
            }
            free(u); free(p);
        }
    }
    fclose(fp);
}

/* 勾选记住则保存，取消勾选则删除本地保存文件 */
static void save_login_credential(const wchar_t *user, const wchar_t *pass, int remember)
{
    if (!remember) { remove(F_LOGIN); return; }
    {
        FILE *fp = fopen(F_LOGIN, "w");
        char *u, *p;
        if (!fp) return;
        u = w2u(user); p = w2u(pass);
        if (u && p) fprintf(fp, "%s|%s\n", u, p);
        free(u); free(p);
        fclose(fp);
    }
}

/* 让复选框在白色卡片上透明显示背景 */
static LRESULT CALLBACK RememberProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_ERASEBKGND) {
        RECT r; GetClientRect(hwnd, &r);
        FillRect((HDC)wp, &r, hBrushCard);
        return TRUE;
    }
    return CallWindowProcW(g_remember_orig_proc, hwnd, msg, wp, lp);
}

static LRESULT CALLBACK LoginProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_LOGIN_CANCEL) { g_login_done = 2; DestroyWindow(hwnd); return 0; }
        if (id == ID_LOGIN_OK || id == IDOK) {
            wchar_t u[64], p[64];
            GetWindowTextW(g_login_ctrl[0], u, 64);
            GetWindowTextW(g_login_ctrl[1], p, 64);
            if (u[0] == 0) { MessageBoxW(hwnd, L"请输入用户名", L"登录", MB_ICONWARNING); return 0; }
            if (wcscmp(u, LOGIN_USER) != 0 || wcscmp(p, LOGIN_PASS) != 0) {
                SetWindowTextW(g_login_hint, L"账号或密码不正确，请重试");
                SetWindowTextW(g_login_ctrl[1], L"");
                SetFocus(g_login_ctrl[1]);
                MessageBeep(MB_ICONHAND);
                return 0;
            }
            wcsncpy(g_login_user, u, 63);
            g_login_user[63] = 0;
            save_login_credential(u, p,
                SendMessageW(g_login_remember, BM_GETCHECK, 0, 0) == BST_CHECKED);
            g_login_done = 1;
            DestroyWindow(hwnd);
            return 0;
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_RETURN) { SendMessageW(hwnd, WM_COMMAND, ID_LOGIN_OK, 0); return 0; }
        if (wp == VK_ESCAPE) { g_login_done = 2; DestroyWindow(hwnd); return 0; }
        return 0;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        RECT r, card;
        HBRUSH b;
        SetRect(&r, 0, 0, PX(430), PX(386));
        FillRect(dc, &r, hBrushBg);
        SetRect(&r, 0, 0, PX(430), PX(116));
        draw_gradient_rect(dc, &r, C_SIDE_TOP, C_SIDE_BOT, 1);
        SetRect(&r, 0, 0, PX(430), PX(4));
        draw_gradient_rect(dc, &r, C_BLUE, RGB(6, 182, 212), 0);
        /* 品牌圆形徽标 */
        { RECT logo = { PX(26), PX(30), PX(74), PX(78) };
          b = CreateSolidBrush(C_BLUE);
          fill_round(dc, &logo, 14, b, NULL);
          DeleteObject(b);
          SetBkMode(dc, TRANSPARENT);
          SetTextColor(dc, RGB(255, 255, 255));
          SelectObject(dc, hFontBig);
          DrawTextW(dc, L"环", -1, &logo, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        }
        SetRect(&card, PX(22), PX(96), PX(408), PX(370));
        fill_round(dc, &card, 14, hBrushCard, hPenLine);
        SetRect(&r, PX(22), PX(96), PX(27), PX(140));
        b = CreateSolidBrush(C_BLUE);
        FillRect(dc, &r, b);
        DeleteObject(b);
        draw_input_border(dc, hwnd, g_login_ctrl[0]);
        draw_input_border(dc, hwnd, g_login_ctrl[1]);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        if (((LPDRAWITEMSTRUCT)lp)->CtlType == ODT_BUTTON) {
            paint_button((LPDRAWITEMSTRUCT)lp);
            return TRUE;
        }
        return 0;
    case WM_CTLCOLORSTATIC: {
        int cid = GetDlgCtrlID((HWND)lp);
        HDC dc = (HDC)wp;
        if (cid >= 4210 && cid <= 4212) {
            SetTextColor(dc, cid == 4210 ? RGB(255, 255, 255) : RGB(160, 190, 226));
            SetBkMode(dc, TRANSPARENT);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        if (cid == ID_LOGIN_HINT) {
            SetTextColor(dc, RGB(219, 68, 68));
            SetBkColor(dc, C_CARD);
            return (LRESULT)hBrushCard;
        }
        if (cid == ID_LOGIN_REMEMBER) {
            SetTextColor(dc, C_TXT);
            SetBkMode(dc, TRANSPARENT);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        SetTextColor(dc, cid == 4220 ? C_TXT : C_MUTE);
        SetBkColor(dc, C_CARD);
        return (LRESULT)hBrushCard;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, C_TXT);
        SetBkColor((HDC)wp, C_CARD);
        return (LRESULT)hBrushCard;
    case WM_CLOSE:
        g_login_done = 2;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        g_login = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* 返回 1 = 登录成功，2 = 取消/退出，0 = 消息循环结束 */
static int show_login(HINSTANCE hInst)
{
    WNDCLASSW wc; MSG msg; RECT rc;
    int x, y;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = LoginProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"EnvLoginWin";
    RegisterClassW(&wc);

    rc.left = 0; rc.top = 0; rc.right = PX(430); rc.bottom = PX(386);
    AdjustWindowRect(&rc, style, FALSE);
    x = (GetSystemMetrics(SM_CXSCREEN) - (rc.right - rc.left)) / 2;
    y = (GetSystemMetrics(SM_CYSCREEN) - (rc.bottom - rc.top)) / 2;
    g_login = CreateWindowW(L"EnvLoginWin", L"用户登录 · 环境监测分析系统",
                             style, x, y, rc.right - rc.left, rc.bottom - rc.top,
                             NULL, NULL, hInst, NULL);
    if (!g_login) return 2;

    make_ctrl(g_login, L"STATIC", L"环境监测分析系统", SS_LEFT, 86, 34, 300, 26, 4210, hFontBig);
    make_ctrl(g_login, L"STATIC", L"ENVIRONMENTAL MONITORING SYSTEM", SS_LEFT, 88, 64, 300, 20, 4211, hFont);
    make_ctrl(g_login, L"STATIC", L"用户登录", SS_LEFT, 46, 116, 200, 26, 4220, hFontBold);
    make_ctrl(g_login, L"STATIC", L"请输入账号与密码以继续  ·  默认 admin / 123456", SS_LEFT, 46, 144, 350, 20, 4221, hFont);
    make_ctrl(g_login, L"STATIC", L"用户名", SS_LEFT, 46, 174, 100, 20, 4222, hFont);
    make_ctrl(g_login, L"STATIC", L"密码", SS_LEFT, 46, 228, 100, 20, 4223, hFont);
    g_login_hint = make_ctrl(g_login, L"STATIC", L"", SS_LEFT, 46, 348, 340, 20, ID_LOGIN_HINT, hFont);

    g_login_ctrl[0] = make_ctrl(g_login, L"EDIT", L"", ES_AUTOHSCROLL,
                                 46, 196, 336, 28, ID_LOGIN_USER, hFont);
    g_login_ctrl[1] = make_ctrl(g_login, L"EDIT", L"", ES_AUTOHSCROLL | ES_PASSWORD,
                                 46, 250, 336, 28, ID_LOGIN_PASS, hFont);
    g_login_remember = make_ctrl(g_login, L"BUTTON", L"记住账号密码", BS_AUTOCHECKBOX,
                                 46, 284, 160, 22, ID_LOGIN_REMEMBER, hFont);
    g_remember_orig_proc = (WNDPROC)SetWindowLongPtrW(g_login_remember, GWLP_WNDPROC,
                                                      (LONG_PTR)RememberProc);
    g_login_ctrl[2] = make_ctrl(g_login, L"BUTTON", L"登  录", BS_OWNERDRAW,
                                 46, 312, 160, 32, ID_LOGIN_OK, hFontBold);
    g_login_ctrl[3] = make_ctrl(g_login, L"BUTTON", L"取  消", BS_OWNERDRAW,
                                 222, 312, 160, 32, ID_LOGIN_CANCEL, hFont);

    {
        wchar_t saved_u[64], saved_p[64];
        int remember = 0;
        load_saved_login(saved_u, 64, saved_p, 64, &remember);
        if (remember) {
            set_text(g_login_ctrl[0], saved_u);
            set_text(g_login_ctrl[1], saved_p);
            SendMessageW(g_login_remember, BM_SETCHECK, BST_CHECKED, 0);
        }
    }

    ShowWindow(g_login, SW_SHOWNORMAL);
    UpdateWindow(g_login);
    {
        wchar_t u[64];
        GetWindowTextW(g_login_ctrl[0], u, 64);
        SetFocus(u[0] ? g_login_ctrl[2] : g_login_ctrl[0]);
    }
    g_login_done = 0;
    while (g_login_done == 0 && GetMessageW(&msg, NULL, 0, 0) > 0) {
        /* 键盘消息会被 IsDialogMessageW 派发给当前输入框，窗口过程收不到，
           因此在消息循环层直接捕获回车，实现任意输入框内回车确认登录 */
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            SendMessageW(g_login, WM_COMMAND, ID_LOGIN_OK, 0);
            continue;
        }
        if (!IsDialogMessageW(g_login, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (g_login_done == 0) g_login_done = 2;
    return g_login_done;
}

/* ---------------- 报表预览窗口 ---------------- */

static LRESULT CALLBACK ReportProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == ID_REP_CLOSE) { g_report_done = 2; DestroyWindow(hwnd); return 0; }
        if (id == ID_REP_SAVE) {
            wchar_t path[1024] = L"";
            OPENFILENAMEW ofn;
            GetCurrentDirectoryW(1024 - 64, path);
            wcscat(path, L"\\env_report.txt");
            memset(&ofn, 0, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hwnd;
            ofn.lpstrFilter = L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0\0";
            ofn.lpstrFile = path;
            ofn.nMaxFile = 1024;
            ofn.lpstrDefExt = L"txt";
            ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_EXPLORER;
            if (GetSaveFileNameW(&ofn)) {
                if (write_report_file(path, g_report_text)) {
                    MessageBoxW(hwnd, L"报表已保存", L"报表中心", MB_ICONINFORMATION);
                    g_report_done = 1;
                    DestroyWindow(hwnd);
                } else {
                    MessageBoxW(hwnd, L"无法写入所选文件，请更换保存位置", L"报表中心", MB_ICONERROR);
                }
            }
            return 0;
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        RECT r, card;
        SetRect(&r, 0, 0, PX(860), PX(660));
        FillRect(dc, &r, hBrushBg);
        SetRect(&r, 0, 0, PX(860), PX(4));
        draw_gradient_rect(dc, &r, C_BLUE, RGB(6, 182, 212), 0);
        SetRect(&card, PX(10), PX(10), PX(850), PX(650));
        fill_round(dc, &card, 12, hBrushCard, hPenLine);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        if (((LPDRAWITEMSTRUCT)lp)->CtlType == ODT_BUTTON) {
            paint_button((LPDRAWITEMSTRUCT)lp);
            return TRUE;
        }
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        if (GetDlgCtrlID((HWND)lp) == ID_REP_TITLE) {
            SetTextColor(dc, RGB(255, 255, 255));
            SetBkMode(dc, TRANSPARENT);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        SetTextColor(dc, C_MUTE);
        SetBkColor(dc, C_BG);
        return (LRESULT)hBrushBg;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, C_TXT);
        SetBkColor((HDC)wp, C_CARD);
        return (LRESULT)hBrushCard;
    case WM_CLOSE:
        g_report_done = 2;
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (hFontReport) { DeleteObject(hFontReport); hFontReport = NULL; }
        g_report = NULL;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void show_report_preview(HWND parent, HINSTANCE hInst)
{
    WNDCLASSW wc; RECT pr; MSG msg; int x, y;
    wchar_t *w;

    if (g_report) { SetForegroundWindow(g_report); return; }
    g_report_text = build_report_text();
    if (!g_report_text) return;
    w = u2w(g_report_text);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = ReportProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"EnvReportPreview";
    RegisterClassW(&wc);

    GetWindowRect(parent, &pr);
    x = pr.left + ((pr.right - pr.left) - PX(860)) / 2;
    y = pr.top  + ((pr.bottom - pr.top) - PX(660)) / 2;
    g_report = CreateWindowW(L"EnvReportPreview", L"报表预览 · 选择性保存",
                             WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                             x, y, PX(860), PX(660), parent, NULL, hInst, NULL);
    if (!g_report) { free(w); free(g_report_text); g_report_text = NULL; return; }

    make_ctrl(g_report, L"STATIC", L"报表预览", SS_LEFT, 20, 14, 300, 28, ID_REP_TITLE, hFontBold);
    make_ctrl(g_report, L"STATIC", L"请核对下方内容，点击「保存为…」选择保存位置与文件名",
              SS_LEFT, 20, 66, 700, 20, 4314, hFont);
    hFontReport = CreateFontW(PX(-16), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                              OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_NATURAL_QUALITY,
                              DEFAULT_PITCH, L"Microsoft YaHei");
    g_report_edit = make_ctrl(g_report, L"EDIT", L"",
                              WS_BORDER | ES_MULTILINE | ES_READONLY |
                              WS_VSCROLL | WS_TABSTOP,
                              20, 92, 816, 496, ID_REP_TEXT,
                              hFontReport ? hFontReport : hFont);
    SetWindowTextW(g_report_edit, w ? w : L"");
    free(w);
    make_ctrl(g_report, L"BUTTON", L"保存为…", BS_OWNERDRAW,
              560, 604, 130, 34, ID_REP_SAVE, hFontBold);
    make_ctrl(g_report, L"BUTTON", L"关  闭", BS_OWNERDRAW,
              706, 604, 130, 34, ID_REP_CLOSE, hFont);

    EnableWindow(parent, FALSE);
    ShowWindow(g_report, SW_SHOWNORMAL);
    UpdateWindow(g_report);
    SetFocus(g_report_edit);
    g_report_done = 0;
    while (g_report_done == 0 && GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
    free(g_report_text);
    g_report_text = NULL;
}

/* ---------------- 统计图表（统计分析页） ---------------- */

static void chart_card(HDC dc, int x0, int y0, int x1, int y1, const wchar_t *title)
{
    RECT r;
    HBRUSH b;
    SetRect(&r, PX(x0), PX(y0), PX(x1), PX(y1));
    fill_round(dc, &r, 12, hBrushCard, hPenLine);
    SetRect(&r, PX(x0 + 12), PX(y0 + 10), PX(x0 + 16), PX(y0 + 30));
    b = CreateSolidBrush(C_ACCENT);
    FillRect(dc, &r, b);
    DeleteObject(b);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, C_TXT);
    SelectObject(dc, hFontBold);
    SetRect(&r, PX(x0 + 24), PX(y0 + 6), PX(x1 - 10), PX(y0 + 32));
    DrawTextW(dc, title, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    SelectObject(dc, hFont);
}

static void chart_text(HDC dc, int x0, int y0, int x1, int y1,
                       const wchar_t *s, COLORREF col, DWORD fmt)
{
    RECT r;
    SetRect(&r, PX(x0), PX(y0), PX(x1), PX(y1));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, col);
    DrawTextW(dc, s, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | fmt);
}

static void chart_bar(HDC dc, int x0, int y, int total_w, int w, COLORREF col)
{
    RECT r; HBRUSH b;
    SetRect(&r, PX(x0), PX(y), PX(x0 + total_w), PX(y + 8));
    b = CreateSolidBrush(C_BAR_BG);
    FillRect(dc, &r, b);
    DeleteObject(b);
    if (w > 0) {
        SetRect(&r, PX(x0), PX(y), PX(x0 + w), PX(y + 8));
        b = CreateSolidBrush(col);
        FillRect(dc, &r, b);
        DeleteObject(b);
    }
}

/* 近 7 个采样日的记录数与超标数折线图 */
static void chart_trend(HDC dc, int x0, int y0, int x1, int y1)
{
    int i, maxv = 1, base = y1 - 34, top = y0 + 52, left = x0 + 38, right = x1 - 16;
    wchar_t buf[64];
    HPEN pen, grid;
    HBRUSH b;
    const Stats *st = stats();
    const int *sc = st->day_cnt + (st->ndays > 14 ? st->ndays - 14 : 0);
    const int *sa = st->day_alert + (st->ndays > 14 ? st->ndays - 14 : 0);
    const char (*show)[11] = st->day + (st->ndays > 14 ? st->ndays - 14 : 0);
    int ns = st->ndays < 14 ? st->ndays : 14;

    for (i = 0; i < ns; ++i)
        if (sc[i] > maxv) maxv = sc[i];
    if (!ns) { chart_text(dc, x0 + 30, y0 + 90, x1 - 20, y0 + 120, L"暂无采样数据", C_MUTE, DT_CENTER); return; }

    grid = CreatePen(PS_SOLID, 1, C_LINE);
    SelectObject(dc, grid);
    for (i = 0; i <= 2; ++i) {
        int y = base - (base - top) * i / 2;
        MoveToEx(dc, PX(left), PX(y), NULL);
        LineTo(dc, PX(right), PX(y));
        swprintf(buf, 64, L"%d", maxv * i / 2);
        chart_text(dc, x0 + 6, y - 9, x0 + 34, y + 9, buf, C_MUTE, DT_RIGHT);
    }
    SelectObject(dc, GetStockObject(BLACK_PEN));
    DeleteObject(grid);

    /* 超标次数红色虚线 */
    {
        HPEN dash = CreatePen(PS_DASH, 1, C_RED);
        SelectObject(dc, dash);
        for (i = 0; i < ns; ++i) {
            int x = ns == 1 ? (left + right) / 2 : left + (right - left) * i / (ns - 1);
            int y = base - (int)((base - top) * (double)sa[i] / maxv);
            if (i == 0) MoveToEx(dc, PX(x), PX(y), NULL); else LineTo(dc, PX(x), PX(y));
        }
        SelectObject(dc, GetStockObject(BLACK_PEN));
        DeleteObject(dash);
    }
    pen = CreatePen(PS_SOLID, 2, C_ACCENT);
    SelectObject(dc, pen);
    for (i = 0; i < ns; ++i) {
        int x = ns == 1 ? (left + right) / 2 : left + (right - left) * i / (ns - 1);
        int y = base - (int)((base - top) * (double)sc[i] / maxv);
        if (i == 0) MoveToEx(dc, PX(x), PX(y), NULL); else LineTo(dc, PX(x), PX(y));
    }
    SelectObject(dc, GetStockObject(BLACK_PEN));
    DeleteObject(pen);
    for (i = 0; i < ns; ++i) {
        int x = ns == 1 ? (left + right) / 2 : left + (right - left) * i / (ns - 1);
        int y = base - (int)((base - top) * (double)sc[i] / maxv);
        HPEN p = CreatePen(PS_SOLID, 1, C_ACCENT);
        b = CreateSolidBrush(C_CARD);
        SelectObject(dc, b); SelectObject(dc, p);
        Ellipse(dc, PX(x - 4), PX(y - 4), PX(x + 4), PX(y + 4));
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        SelectObject(dc, GetStockObject(BLACK_PEN));
        DeleteObject(b); DeleteObject(p);
        if (sa[i] > 0) {
            b = CreateSolidBrush(C_RED);
            { RECT r; SetRect(&r, PX(x - 4), PX(base + 6), PX(x + 4), PX(base + 14));
              FillRect(dc, &r, b); }
            DeleteObject(b);
        }
        if (i % 3 == 0 || i == ns - 1) {
            wchar_t *w = u2w(show[i] + 5);
            int lx = x - 22, rx = x + 22;
            if (lx < x0 + 8) lx = x0 + 8;
            if (rx > x1 - 8) rx = x1 - 8;
            chart_text(dc, lx, base + 16, rx, base + 32, w ? w : L"", C_MUTE, DT_CENTER);
            free(w);
        }
    }
}

/* 各监测项目达标率横条 */
static void chart_items(HDC dc, int x0, int y0, int x1, int y1)
{
    int i, shown = 0;
    int step = 19, first = y0 + 40;
    int max_rows = (y1 - 12 - first) / step + 1;   /* 底部留白，行数按卡片高度自适应 */
    wchar_t buf[64];
    const Stats *st = stats();
    if (max_rows > 6) max_rows = 6;
    if (max_rows < 0) max_rows = 0;
    for (i = 0; i < g_data.limit_count && shown < max_rows; ++i) {
        int cnt = st->by_item[i].cnt, al = st->by_item[i].alerts;
        double rate;
        COLORREF col;
        int y = first + shown * step;
        wchar_t *w;
        if (!cnt) continue;
        rate = (cnt - al) * 100.0 / cnt;
        col = rate >= 95 ? C_GREEN : (rate >= 85 ? C_ACCENT : RGB(251, 146, 60));
        w = u2w(g_data.limits[i].item);
        chart_text(dc, x0 + 14, y - 6, x0 + 78, y + 12, w ? w : L"", C_TXT, DT_LEFT);
        free(w);
        chart_bar(dc, x0 + 82, y + 1, x1 - x0 - 160, (int)((x1 - x0 - 160.0) * rate / 100.0), col);
        swprintf(buf, 64, L"%.1f%%", rate);
        chart_text(dc, x1 - 66, y - 6, x1 - 12, y + 12, buf, col, DT_RIGHT);
        shown++;
    }
    if (!shown) chart_text(dc, x0 + 14, y0 + 80, x1 - 14, y0 + 110, L"暂无采样数据", C_MUTE, DT_CENTER);
}

/* 采样量最多的站点排行 */
static void chart_stations(HDC dc, int x0, int y0, int x1, int y1)
{
    int idx[50], cnt[50], n = 0, i, j, maxv = 1, shown;
    wchar_t buf[64];
    const Stats *st = stats();
    if (g_data.station_count > 50) return;
    for (i = 0; i < g_data.station_count; ++i) {
        cnt[n] = st->by_station[i].cnt;
        idx[n] = i; n++;
    }
    for (i = 0; i < n; ++i)
        for (j = 0; j < n - i - 1; ++j)
            if (cnt[j] < cnt[j + 1]) {
                int t = cnt[j]; cnt[j] = cnt[j + 1]; cnt[j + 1] = t;
                t = idx[j]; idx[j] = idx[j + 1]; idx[j + 1] = t;
            }
    if (cnt[0] > maxv) maxv = cnt[0];
    shown = n < 5 ? n : 5;
    for (i = 0; i < shown; ++i) {
        int y = y0 + 40 + i * 24;
        wchar_t *w;
        if (cnt[i] == 0) break;
        w = u2w(g_data.stations[idx[i]].name);
        chart_text(dc, x0 + 14, y - 6, x0 + 108, y + 16, w ? w : L"", C_TXT, DT_LEFT);
        free(w);
        chart_bar(dc, x0 + 112, y + 1, 100, (int)(100.0 * cnt[i] / maxv),
                  i == 0 ? C_ACCENT : RGB(47, 129, 247));
        swprintf(buf, 64, L"%d 条", cnt[i]);
        chart_text(dc, x1 - 56, y - 6, x1 - 12, y + 16, buf, C_MUTE, DT_RIGHT);
    }
    if (!shown || cnt[0] == 0)
        chart_text(dc, x0 + 14, y0 + 70, x1 - 14, y0 + 100, L"暂无采样数据", C_MUTE, DT_CENTER);
}

/* 各项目记录数横条 */
static void chart_item_counts(HDC dc, int x0, int y0, int x1, int y1)
{
    int i, shown = 0, maxv = 1;
    wchar_t buf[64];
    int cnt[MAX_ITEMS];
    const Stats *st = stats();
    for (i = 0; i < g_data.limit_count && i < MAX_ITEMS; ++i) {
        cnt[i] = st->by_item[i].cnt;
        if (cnt[i] > maxv) maxv = cnt[i];
    }
    for (i = 0; i < g_data.limit_count && shown < 5; ++i) {
        int y = y0 + 40 + shown * 24;
        wchar_t *w;
        if (cnt[i] == 0) continue;
        w = u2w(g_data.limits[i].item);
        chart_text(dc, x0 + 14, y - 6, x0 + 78, y + 16, w ? w : L"", C_TXT, DT_LEFT);
        free(w);
        chart_bar(dc, x0 + 82, y + 1, 110, (int)(110.0 * cnt[i] / maxv),
                  cnt[i] >= maxv * 0.7 ? C_GREEN : C_ACCENT);
        swprintf(buf, 64, L"%d", cnt[i]);
        chart_text(dc, x1 - 48, y - 6, x1 - 12, y + 16, buf, C_MUTE, DT_RIGHT);
        shown++;
    }
    if (!shown) chart_text(dc, x0 + 14, y0 + 70, x1 - 14, y0 + 100, L"暂无采样数据", C_MUTE, DT_CENTER);
    (void)y1;
}

/* 最近超标预警 */
static void chart_alerts(HDC dc, int x0, int y0, int x1, int y1)
{
    int i, shown = 0, alerts, handled;
    wchar_t buf[128];
    alerts = count_alerts(&g_data, &handled);
    for (i = g_data.record_count - 1; i >= 0 && shown < 4; --i) {
        const Record *r = &g_data.records[i];
        int y = y0 + 42 + shown * 30;
        if (!r->alert) continue;
        {
            wchar_t *sn = u2w(station_name(&g_data, r->station_id));
            wchar_t *it = u2w(r->item);
            swprintf(buf, 128, L"%ls · %ls", sn ? sn : L"", it ? it : L"");
            free(sn); free(it);
        }
        chart_text(dc, x0 + 14, y, x1 - 92, y + 22, buf, C_TXT, DT_LEFT);
        {
            wchar_t *un = u2w(r->unit);
            swprintf(buf, 128, L"%.6g %ls", r->value, un ? un : L"");
            free(un);
        }
        chart_text(dc, x1 - 86, y, x1 - 14, y + 22, buf,
                    r->handled ? C_GREEN : C_RED, DT_RIGHT);
        shown++;
    }
    if (!shown) chart_text(dc, x0 + 14, y0 + 70, x1 - 14, y0 + 100, L"暂无超标预警", C_MUTE, DT_CENTER);
    (void)alerts; (void)y1;
}

/* 表格类视图的顶部说明卡 */
static void header_card(HDC dc, const wchar_t *title, const wchar_t *sub, const wchar_t *right)
{
    RECT r;
    SetRect(&r, PX(SIDE_W + 16), PX(84), PX(CLIENT_W - 16), PX(160));
    fill_round(dc, &r, 12, hBrushCard, hPenLine);
    SelectObject(dc, hFontBold);
    chart_text(dc, SIDE_W + 32, 94, SIDE_W + 290, 120, title, C_TXT, DT_LEFT);
    SelectObject(dc, hFont);
    /* 说明文字放在按钮下方并限制宽度，按钮区（右上）不再压住任何文字 */
    chart_text(dc, SIDE_W + 32, 134, CLIENT_W - 380, 158, sub ? sub : L"", C_MUTE, DT_LEFT);
    chart_text(dc, CLIENT_W - 370, 134, CLIENT_W - 30, 158, right ? right : L"", C_MUTE, DT_RIGHT);
}

/* KPI 卡片（带小圆点、主数值与说明） */
static void kpi_card(HDC dc, int x0, int y0, int x1,
                     const wchar_t *label, const wchar_t *value,
                     const wchar_t *sub, COLORREF dot)
{
    RECT r; HBRUSH b;
    SetRect(&r, PX(x0), PX(y0), PX(x1), PX(y0 + 82));
    fill_round(dc, &r, 10, hBrushCard, hPenLine);
    b = CreateSolidBrush(dot);
    SelectObject(dc, b);
    Ellipse(dc, PX(x0 + 14), PX(y0 + 15), PX(x0 + 23), PX(y0 + 24));
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    DeleteObject(b);
    chart_text(dc, x0 + 29, y0 + 8, x1 - 8, y0 + 30, label, C_MUTE, DT_LEFT);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, C_TXT);
    SelectObject(dc, hFontBig);
    SetRect(&r, PX(x0 + 14), PX(y0 + 28), PX(x1 - 8), PX(y0 + 60));
    DrawTextW(dc, value, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    SelectObject(dc, hFont);
    chart_text(dc, x0 + 14, y0 + 58, x1 - 8, y0 + 80, sub ? sub : L"", C_MUTE, DT_LEFT);
}

/* 空气类 / 水质类 / 噪声类达标率 */
static void chart_types(HDC dc, int x0, int y0, int x1, int y1)
{
    static const wchar_t *names[3] = { L"空气类", L"水质类", L"噪声类" };
    COLORREF cols[3] = { C_BLUE, C_GREEN, C_ORANGE };
    int i;
    const Stats *st = stats();
    for (i = 0; i < 3; ++i) {
        int cnt = st->by_type[i].cnt, al = st->by_type[i].alerts;
        int y = y0 + 54 + i * 34;
        double rate;
        wchar_t buf[64];
        rate = cnt ? (cnt - al) * 100.0 / cnt : 0;
        chart_text(dc, x0 + 14, y - 14, x0 + 88, y + 10, names[i], C_TXT, DT_LEFT);
        chart_bar(dc, x0 + 92, y - 2, x1 - x0 - 170,
                  (int)((x1 - x0 - 170) * rate / 100.0), cols[i]);
        swprintf(buf, 64, L"%.1f%%", rate);
        chart_text(dc, x1 - 68, y - 14, x1 - 12, y + 10, buf, C_MUTE, DT_RIGHT);
    }
    chart_text(dc, x0 + 14, y1 - 24, x1 - 12, y1 - 6,
               L"蓝色 / 绿色 / 橙色横条为 100% 达标参考线", C_MUTE, DT_LEFT);
}

/* 双因子相关性散点：PM2.5 与 PM10 同站点同日配对 */
static void chart_scatter(HDC dc, int x0, int y0, int x1, int y1)
{
    int i, j, n = 0, left = x0 + 46, right = x1 - 16, top = y0 + 46, bottom = y1 - 26;
    double maxx = 1, maxy = 1;
    double px[160], py[160];
    HPEN grid = CreatePen(PS_SOLID, 1, C_LINE);
    HBRUSH b = CreateSolidBrush(C_BLUE);
    for (i = 0; i < g_data.record_count && n < 160; ++i) {
        const Record *a = &g_data.records[i];
        if (strcmp(a->item, "PM2.5") != 0) continue;
        for (j = 0; j < g_data.record_count; ++j) {
            const Record *c = &g_data.records[j];
            if (c->station_id != a->station_id) continue;
            if (strcmp(c->item, "PM10") != 0) continue;
            if (strncmp(c->datetime, a->datetime, 10) == 0) {
                px[n] = a->value; py[n] = c->value;
                if (px[n] > maxx) maxx = px[n];
                if (py[n] > maxy) maxy = py[n];
                n++;
                break;
            }
        }
    }
    SelectObject(dc, grid);
    for (i = 0; i <= 2; ++i) {
        int y = bottom - (bottom - top) * i / 2;
        MoveToEx(dc, PX(left), PX(y), NULL); LineTo(dc, PX(right), PX(y));
        { wchar_t t[32]; swprintf(t, 32, L"%d", (int)(maxy * i / 2));
          chart_text(dc, x0 + 6, y - 9, left - 4, y + 9, t, C_MUTE, DT_RIGHT); }
    }
    SelectObject(dc, GetStockObject(BLACK_PEN));
    DeleteObject(grid);
    for (i = 0; i < n; ++i) {
        int x = left + (int)((right - left) * px[i] / maxx);
        int y = bottom - (int)((bottom - top) * py[i] / maxy);
        SelectObject(dc, b);
        Ellipse(dc, PX(x - 3), PX(y - 3), PX(x + 3), PX(y + 3));
        SelectObject(dc, GetStockObject(NULL_BRUSH));
    }
    DeleteObject(b);
    chart_text(dc, left, bottom + 4, right, bottom + 22, L"PM2.5  →", C_MUTE, DT_CENTER);
    if (!n) chart_text(dc, x0 + 20, y0 + 80, x1 - 12, y0 + 110, L"暂无配对样本", C_MUTE, DT_CENTER);
}

static void draw_dashboard(HDC dc)
{
    int i, alerts, handled, online;
    const int *lvl;
    double mean, mx, stddev;
    wchar_t b1[64], b2[64], b3[64], b4[64], b5[64];
    char today[32];
    const Stats *st = stats();
    const int xa = SIDE_W + 16, xb = SIDE_W + 484;
    const int xc = SIDE_W + 492, xd = SIDE_W + 948;
    const int p0 = SIDE_W + 16, p1 = SIDE_W + 324;
    const int p2 = SIDE_W + 332, p3 = SIDE_W + 640;
    const int p4 = SIDE_W + 648, p5 = SIDE_W + 948;

    alerts = st->alerts; handled = st->handled; lvl = st->levels;
    mean = st->mean; mx = st->max; stddev = st->stddev;
    now_string(today, sizeof(today)); today[10] = 0;
    online = 0;
    for (i = 0; i < g_data.station_count; ++i)
        if (strcmp(g_data.stations[i].status, "在线") == 0) online++;

    if (g_view == 0) {  /* 总览驾驶舱 */
        swprintf(b1, 64, L"%d 个", g_data.station_count);
        swprintf(b2, 64, L"%d 条", g_data.record_count);
        swprintf(b3, 64, L"%.1f%%", g_data.record_count ? (g_data.record_count - alerts) * 100.0 / g_data.record_count : 0.0);
        swprintf(b4, 64, L"%d 条", alerts - handled);
        swprintf(b5, 64, L"%d 条", st->today);
        {
            wchar_t s1[64], s2[64], s3[64], s4[64], s5[64];
            wchar_t *wtoday = u2w(today);
            swprintf(s1, 64, L"在线 %d · 维护 / 离线 %d", online, g_data.station_count - online);
            swprintf(s2, 64, L"总记录 %d 条", g_data.record_count);
            swprintf(s3, 64, L"达标 %d / %d", g_data.record_count - alerts, g_data.record_count);
            swprintf(s4, 64, L"其中红色预警 %d 条", lvl[2]);
            swprintf(s5, 64, L"统计日期 %ls", wtoday ? wtoday : L"-");
            free(wtoday);
            kpi_card(dc, p0,       84, p0 + 180,      L"监测站点",     b1, s1, C_BLUE);
            kpi_card(dc, p0 + 188, 84, p0 + 368,      L"有效监测记录", b2, s2, C_GREEN);
            kpi_card(dc, p0 + 376, 84, p0 + 556,      L"综合达标率",   b3, s3, C_GREEN);
            kpi_card(dc, p0 + 564, 84, p0 + 744,      L"未关闭预警",   b4, s4, C_RED);
            kpi_card(dc, p0 + 752, 84, p0 + 932,      L"今日采样量",   b5, s5, C_ORANGE);
        }
        chart_card(dc, xa, 172, xb, 330, L"近 14 日采样量与超标情况");
        chart_card(dc, xc, 172, xd, 330, L"监测类型达标率");
        chart_card(dc, p0, 336, p1, 490, L"站点采样量排行");
        chart_card(dc, p2, 336, p3, 490, L"监测项目统计");
        chart_card(dc, p4, 336, p5, 490, L"最新超标预警");
        chart_trend(dc, xa, 172, xb, 330);
        chart_types(dc, xc, 172, xd, 330);
        chart_stations(dc, p0, 336, p1, 490);
        chart_item_counts(dc, p2, 336, p3, 490);
        chart_alerts(dc, p4, 336, p5, 490);
        return;
    }
    if (g_view == 4) {  /* 统计分析 */
        swprintf(b1, 64, L"%d 条", g_data.record_count);
        swprintf(b2, 64, L"%.2f", mean);
        swprintf(b3, 64, L"%.2f", mx);
        swprintf(b4, 64, L"%.2f", stddev);
        swprintf(b5, 64, L"%.1f%%", g_data.record_count ? (g_data.record_count - alerts) * 100.0 / g_data.record_count : 0.0);
        kpi_card(dc, p0,       84, p0 + 180, L"有效样本", b1, L"近 30 日采样", C_BLUE);
        kpi_card(dc, p0 + 188, 84, p0 + 368, L"平均值",   b2, L"全部因子实测均值", C_GREEN);
        kpi_card(dc, p0 + 376, 84, p0 + 556, L"最大值",   b3, L"样本最大值", C_ORANGE);
        kpi_card(dc, p0 + 564, 84, p0 + 744, L"标准差",   b4, L"波动程度", C_BLUE_LT);
        kpi_card(dc, p0 + 752, 84, p0 + 932, L"达标率",   b5, L"按全部记录计算", C_GREEN);
        chart_card(dc, xa, 172, xb, 330, L"采样与超标趋势（日均值）");
        chart_card(dc, xc, 172, xd, 330, L"各因子达标率排行");
        chart_card(dc, p0, 336, p1, 490, L"站点均值对比");
        chart_card(dc, p2, 336, p3, 490, L"监测项目统计");
        chart_card(dc, p4, 336, p5, 490, L"双因子相关性（PM2.5 / PM10）");
        chart_trend(dc, xa, 172, xb, 330);
        chart_items(dc, xc, 172, xd, 330);
        chart_stations(dc, p0, 336, p1, 490);
        chart_item_counts(dc, p2, 336, p3, 490);
        chart_scatter(dc, p4, 336, p5, 490);
        return;
    }
    if (g_view == 5) {  /* 超标预警管理 */
        RECT r;
        swprintf(b1, 64, L"%d 条", alerts - handled);
        swprintf(b2, 64, L"%d 条", lvl[2]);
        swprintf(b3, 64, L"%d 条", lvl[1]);
        swprintf(b4, 64, L"%d 条", lvl[0]);
        kpi_card(dc, p0,       84, p0 + 224, L"未关闭预警", b1, L"待处理 / 处理中", C_RED);
        kpi_card(dc, p0 + 236, 84, p0 + 460, L"红色预警",   b2, L"超标幅度 ≥ 50%", C_RED);
        kpi_card(dc, p0 + 472, 84, p0 + 696, L"橙色预警",   b3, L"超标幅度 20 ~ 50%", C_ORANGE);
        kpi_card(dc, p0 + 708, 84, p0 + 932, L"黄色预警",   b4, L"超标幅度 < 20%", RGB(202, 150, 20));
        SetRect(&r, PX(p0), PX(176), PX(p5), PX(222));
        fill_round(dc, &r, 10, hBrushCard, hPenLine);
        chart_text(dc, p0 + 16, 186, p0 + 420, 212,
                   L"全部级别 · 全部处置状态 · 按时间倒序 · 选中行后点击「处置选中」",
                   C_MUTE, DT_LEFT);
        return;
    }
    switch (g_view) {
    case 1:
        swprintf(b1, 64, L"共 %d 个监测站点", g_data.station_count);
        header_card(dc, L"监测站点台账", L"管理空气、水质、噪声监测点位及其基础信息", b1);
        break;
    case 2:
        swprintf(b1, 64, L"当前因子限值参考：%d 项", g_data.limit_count);
        header_card(dc, L"手工录入监测数据",
                    L"选择站点后自动填充监测因子与限值，保存即时判定超标；点击右上角「＋ 录入监测数据」", b1);
        break;
    case 3:
        swprintf(b1, 64, L"共 %d 条 · 第 1 / %d 页", g_data.record_count,
                 (g_data.record_count + 11) / 12);
        header_card(dc, L"多维度检索监测数据",
                    L"全部站点 / 全部类型 / 全部因子 / 全部状态 · 支持组合筛选、编辑与导出 CSV", b1);
        break;
    case 6:
        header_card(dc, L"环境质量监测日报",
                    L"报表区间 2026-11-27 ~ 2026-12-26 · 总体概况 / 分因子统计 / 站点达标情况",
                    L"生成方式：本地文件 · 无需联网");
        break;
    case 7:
        swprintf(b1, 64, L"共 %d 项监测因子", g_data.limit_count);
        header_card(dc, L"阈值与限值配置",
                    L"修改上限后自动重算全系统达标率与预警；可导入 / 重载、恢复示例数据", b1);
        break;
    }
}

/* ---------------- 窗口过程 ---------------- */

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id >= ID_NAV0 && id < ID_NAV0 + 8) {
            g_view = id - ID_NAV0;
            g_filter_on = 0;
            clear_panel_texts();
            render_view();
            return 0;
        }
        if (id == ID_EXIT) { DestroyWindow(hwnd); return 0; }
        if (id == ID_QUICKADD) {
            show_entry_modal(hwnd, (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE));
            return 0;
        }
        if (id >= ID_ACT0 && id < ID_ACT0 + 4) { show_action_panel(hwnd, id - ID_ACT0); return 0; }
        return 0;
    }
    case WM_SIZE:
        if (hList && wp != SIZE_MINIMIZED) apply_window_layout(hwnd);
        break;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        /* 固定的初始大小，不随最大化时的布局缩放变大 */
        if (g_init_w > 0) {
            mmi->ptMinTrackSize.x = g_init_w;
            mmi->ptMinTrackSize.y = g_init_h;
        }
        return 0;
    }
    case WM_ERASEBKGND:
        /* 背景由 WM_PAINT 完整绘制，跳过默认擦除以避免白/灰底闪现 */
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc = BeginPaint(hwnd, &ps);
        RECT r, card, cli;
        GetClientRect(hwnd, &cli);
        FillRect(dc, &cli, hBrushBg);
        SetWindowOrgEx(dc, -g_offx, -g_offy, NULL);
        /* 左右背景铺满当前窗口，全屏放大后不露出空白 */
        SetRect(&r, 0, 0, PX(SIDE_W), cli.bottom);
        draw_gradient_rect(dc, &r, C_SIDE_TOP, C_SIDE_BOT, 1);
        SetRect(&r, PX(SIDE_W), 0, cli.right, cli.bottom);
        FillRect(dc, &r, hBrushBg);
        SetRect(&r, PX(SIDE_W), 0, PX(SIDE_W + 3), cli.bottom);
        { HBRUSH b = CreateSolidBrush(RGB(37, 99, 235)); FillRect(dc, &r, b); DeleteObject(b); }
        /* 右侧卡片 */
        SetRect(&card, PX(SIDE_W + 16), PX(4), PX(CLIENT_W - 16), PX(78));
        fill_round(dc, &card, 12, hBrushCard, hPenLine);
        /* 标题左侧蓝色装饰条 */
        SetRect(&r, PX(SIDE_W + 30), PX(22), PX(SIDE_W + 35), PX(58));
        { HBRUSH b = CreateSolidBrush(C_ACCENT); FillRect(dc, &r, b); DeleteObject(b); }
        /* 顶部细渐变色带 */
        SetRect(&r, PX(SIDE_W + 18), 0, PX(CLIENT_W - 18), PX(3));
        draw_gradient_rect(dc, &r, C_BLUE, RGB(6, 182, 212), 0);
        draw_dashboard(dc);
        if (view_has_panel(g_view) && !big_table_view()) {
            /* 操作按钮行 */
            SetRect(&card, PX(SIDE_W + 16), PX(496), PX(CLIENT_W - 16), PX(534));
            fill_round(dc, &card, 10, hBrushCard, hPenLine);
        }
        /* 明细表卡片：表格类视图铺满内容区，图表类视图置于底部 */
        SetRect(&card, PX(SIDE_W + 16), PX(big_table_view() ? (g_view == 5 ? 226 : 160) : 540),
                PX(CLIENT_W - 16), PX(700));
        fill_round(dc, &card, 12, hBrushCard, hPenLine);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        if (((LPDRAWITEMSTRUCT)lp)->CtlType == ODT_BUTTON) {
            paint_button((LPDRAWITEMSTRUCT)lp);
            return TRUE;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR *nh = (NMHDR *)lp;
        if (nh->idFrom == ID_LIST && nh->code == NM_CUSTOMDRAW) {
            LPNMLVCUSTOMDRAW cd = (LPNMLVCUSTOMDRAW)lp;
            if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
            if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                int i = (int)cd->nmcd.dwItemSpec;
                BOOL sel = (BOOL)SendMessageW(hList, LVM_GETITEMSTATE, (WPARAM)i, LVIS_SELECTED);
                if (sel) {
                    cd->clrText = RGB(255, 255, 255);
                    cd->clrTextBk = RGB(37, 99, 235);
                } else {
                    int map = (i >= 0 && i < MAX_RECORDS) ? g_sel_map[i] : -1;
                    cd->clrText = C_TXT;
                    cd->clrTextBk = (i % 2) ? C_CARD_ALT : C_CARD;
                    if ((g_view == 0 || g_view == 2 || g_view == 3 || g_view == 5) &&
                        map >= 0 && map < g_data.record_count && g_data.records[map].alert) {
                        double dev = alert_deviation(&g_data, &g_data.records[map]);
                        cd->clrText = alert_level(dev) == 3 ? C_RED :
                                      (alert_level(dev) == 2 ? C_ORANGE : RGB(180, 130, 20));
                        cd->clrTextBk = g_data.records[map].handled ? RGB(230, 246, 239)
                                                                    : RGB(255, 248, 246);
                    }
                }
                return CDRF_NEWFONT;
            }
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    case WM_CTLCOLORSTATIC: {
        int cid = GetDlgCtrlID((HWND)lp);
        HDC dc = (HDC)wp;
        if (cid >= 3600 && cid <= 3620) {
            SetTextColor(dc, (cid >= 3610 && cid <= 3612) ? RGB(122, 140, 170)
                          : (cid == 3601 || cid == 3602 ? RGB(120, 146, 182)
                             : (cid == 3620 ? RGB(160, 176, 200) : RGB(240, 246, 255))));
            SetBkColor(dc, C_SIDE_TOP);
            return (LRESULT)hBrushSide;
        }
        if (cid == 3630) { SetTextColor(dc, C_TXT); SetBkColor(dc, C_BG); return (LRESULT)hBrushBg; }
        if (cid == 3631 || cid == 3633) { SetTextColor(dc, C_MUTE); SetBkColor(dc, C_BG); return (LRESULT)hBrushBg; }
        if (cid == ID_STATUSB) { SetTextColor(dc, C_GREEN); SetBkColor(dc, C_BG); return (LRESULT)hBrushBg; }
        if (cid == 3633) { SetTextColor(dc, C_TXT); SetBkColor(dc, C_CARD); return (LRESULT)hBrushCard; }
        if ((cid >= ID_LBL0 && cid < ID_LBL0 + 3) || cid == 3640) {
            SetTextColor(dc, C_TXT); SetBkColor(dc, C_CARD); return (LRESULT)hBrushCard;
        }
        SetTextColor(dc, C_TXT);
        SetBkColor(dc, C_BG);
        return (LRESULT)hBrushBg;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, C_TXT);
        SetBkColor((HDC)wp, C_CARD);
        return (LRESULT)hBrushCard;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static HWND make_ctrl(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style,
                      int x, int y, int w, int h, int id, HFONT font)
{
    HWND c = CreateWindowW(cls, text, style | WS_CHILD | WS_VISIBLE, PX(x), PX(y), PX(w), PX(h),
                           parent, (HMENU)(INT_PTR)id, NULL, NULL);
    if (c) {
        SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
        if (parent == g_main_hwnd && g_ctrl_n < 160) {
            CtrlRec *rec = &g_ctrl_rec[g_ctrl_n++];
            rec->hw = c; rec->x = x; rec->y = y; rec->w = w; rec->h = h;
            rec->fk = (font == hFontBold) ? 1 : (font == hFontBig) ? 2 : 0;
        }
    }
    return c;
}

static HFONT make_font(int size, int weight)
{
    return CreateFontW(PX(-size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
                       OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_NATURAL_QUALITY,
                       DEFAULT_PITCH, L"Microsoft YaHei");
}

static void rebuild_fonts(void)
{
    if (hFont) DeleteObject(hFont);
    if (hFontBold) DeleteObject(hFontBold);
    if (hFontBig) DeleteObject(hFontBig);
    hFont     = make_font(15, FW_NORMAL);
    hFontBold = make_font(16, FW_BOLD);
    hFontBig  = make_font(22, FW_BOLD);
}

/* 按当前布局比例重排主窗口所有控件并同步字体 */
static void apply_layout_scale(void)
{
    int i;
    rebuild_fonts();
    /* 重排期间禁止逐控件重绘，结束后统一刷新一次，避免全屏切换时卡顿 */
    SendMessageW(g_main_hwnd, WM_SETREDRAW, FALSE, 0);
    for (i = 0; i < g_ctrl_n; ++i) {
        CtrlRec *c = &g_ctrl_rec[i];
        HFONT f = c->fk == 1 ? hFontBold : (c->fk == 2 ? hFontBig : hFont);
        if (!IsWindow(c->hw)) continue;
        SetWindowPos(c->hw, NULL, PX(c->x) + g_offx, PX(c->y) + g_offy,
                     PX(c->w), PX(c->h),
                     SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
        SendMessageW(c->hw, WM_SETFONT, (WPARAM)f, FALSE);
    }
    layout_actions();
    if (hList) {
        HWND hd;
        layout_list();
        SendMessageW(hList, WM_SETFONT, (WPARAM)hFont, FALSE);
        hd = (HWND)SendMessageW(hList, LVM_GETHEADER, 0, 0);
        if (hd) SendMessageW(hd, WM_SETFONT, (WPARAM)hFontBold, FALSE);
    }
    SendMessageW(g_main_hwnd, WM_SETREDRAW, TRUE, 0);
}

/* 系统最大化/还原时按当前客户区尺寸重新计算布局比例 */
static void apply_window_layout(HWND hwnd)
{
    RECT cli;
    double want;
    static int busy = 0;
    if (busy || !g_main_hwnd) return;
    busy = 1;
    /* 取消最大化时若窗口被撑大，恢复到第一次打开时的大小 */
    if (!IsZoomed(hwnd) && g_init_w > 0) {
        RECT wr;
        GetWindowRect(hwnd, &wr);
        if ((wr.right - wr.left) > g_init_w + 2 || (wr.bottom - wr.top) > g_init_h + 2) {
            SetWindowPos(hwnd, NULL, wr.left, wr.top, g_init_w, g_init_h,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            busy = 0;
            return;   /* 随后的 WM_SIZE 会按初始尺寸重排 */
        }
    }
    GetClientRect(hwnd, &cli);
    if (cli.right <= 0 || cli.bottom <= 0) { busy = 0; return; }
    want = cli.right / (CLIENT_W * g_scale);
    if (cli.bottom / (CLIENT_H * g_scale) < want) want = cli.bottom / (CLIENT_H * g_scale);
    if (want < 1.0) want = 1.0;
    if (want > 3.0) want = 3.0;
    if (want - g_layout < 0.001 && g_layout - want < 0.001) { busy = 0; return; }
    g_layout = want;
    g_offx = (cli.right - PX(CLIENT_W)) / 2;
    g_offy = (cli.bottom - PX(CLIENT_H)) / 2;
    if (g_offx < 0) g_offx = 0;
    if (g_offy < 0) g_offy = 0;
    apply_layout_scale();
    /* 只做一次异步刷新，不触发同步绘制或逐控件显隐 */
    RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_ERASE);
    busy = 0;
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmd, int nShow)
{
    WNDCLASSW wc; HWND hwnd; MSG msg; INITCOMMONCONTROLSEX icc;
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
    RECT rc; int i;
    static const int nav_y[8] = { 108, 154, 200, 246, 330, 376, 460, 506 };
    (void)hPrev;
    /* 无窗口模式：按 8 张界面图重新生成本地示例数据 */
    if (cmd && wcsstr(cmd, L"--seed-data")) {
        init_defaults(&g_data);
        save_all(&g_data);
        {
            char *txt = build_report_text();
            if (txt) { write_report_file(L"env_report.txt", txt); free(txt); }
        }
        export_csv();
        return 0;
    }

    /* 必须在创建任何窗口之前声明 DPI 感知并计算缩放比例 */
    enable_dpi_awareness();
    init_dpi_scale();

    icc.dwSize = sizeof(icc); icc.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&icc);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"EnvMonitorWin";
    RegisterClassW(&wc);

    rc.left = 0; rc.top = 0; rc.right = PX(CLIENT_W); rc.bottom = PX(CLIENT_H);
    AdjustWindowRect(&rc, style, FALSE);
    hwnd = CreateWindowW(L"EnvMonitorWin", L"环境监测数据记录与统计分析系统",
                         style, CW_USEDEFAULT, CW_USEDEFAULT,
                         rc.right - rc.left, rc.bottom - rc.top, NULL, NULL, hInst, NULL);
    if (!hwnd) return 1;

    g_main_hwnd = hwnd;
    {
        RECT wr;
        GetWindowRect(hwnd, &wr);
        g_init_w = wr.right - wr.left;
        g_init_h = wr.bottom - wr.top;
    }
    rebuild_fonts();
    hBrushSide   = CreateSolidBrush(C_SIDE_TOP);
    hBrushHi     = CreateSolidBrush(C_BLUE);
    hBrushBtn    = CreateSolidBrush(C_NAV_SEL_A);
    hBrushCard   = CreateSolidBrush(C_CARD);
    hBrushBg     = CreateSolidBrush(C_BG);
    hBrushBlue   = CreateSolidBrush(C_BLUE);
    hBrushStatus = CreateSolidBrush(C_STATUS_BG);
    hBrushSoft   = CreateSolidBrush(C_CARD_ALT);
    hPenLine     = CreatePen(PS_SOLID, 1, C_LINE);
    hPenBlue     = CreatePen(PS_SOLID, 1, C_BLUE);

    /* 先显示登录窗口，取消或关闭则直接退出程序 */
    if (show_login(hInst) != 1) {
        DestroyWindow(hwnd);
        return 0;
    }

    /* 左侧栏：品牌 + 分组 + 导航 + 统计脚注 */
    make_ctrl(hwnd, L"STATIC", L"环  |  环境监测分析系统", SS_LEFT, 18, 18, 190, 28, 3600, hFontBold);
    make_ctrl(hwnd, L"STATIC", L"ENVIRONMENTAL MONITORING", SS_LEFT, 18, 48, 190, 20, 3601, hFont);
    make_ctrl(hwnd, L"STATIC", L"────────────────────", SS_LEFT, 18, 76, 190, 18, 3602, hFont);
    hSideLabel[0] = make_ctrl(hwnd, L"STATIC", L"监测业务", SS_LEFT, 18, 90, 180, 18, 3610, hFontBold);
    hSideLabel[1] = make_ctrl(hwnd, L"STATIC", L"分析与预警", SS_LEFT, 18, 312, 180, 18, 3611, hFontBold);
    hSideLabel[2] = make_ctrl(hwnd, L"STATIC", L"输出与配置", SS_LEFT, 18, 442, 180, 18, 3612, hFontBold);
    for (i = 0; i < 8; ++i)
        hNav[i] = make_ctrl(hwnd, L"BUTTON", NAV_NAMES[i], BS_OWNERDRAW,
                            14, nav_y[i], 188, 38, ID_NAV0 + i, hFont);
    hExit = make_ctrl(hwnd, L"BUTTON", L"退出系统", BS_OWNERDRAW,
                      14, 590, 188, 36, ID_EXIT, hFont);
    hSideFoot = make_ctrl(hwnd, L"STATIC", L"", SS_LEFT, 18, 646, 184, 56, 3620, hFont);

    /* 右侧内容区 */
    hTitle = make_ctrl(hwnd, L"STATIC", L"", SS_LEFT, SIDE_W + 22, 12, 520, 34, 3630, hFontBig);
    hSub   = make_ctrl(hwnd, L"STATIC", L"", SS_LEFT, SIDE_W + 24, 50, 520, 22, 3631, hFont);
    hQuickBtn = make_ctrl(hwnd, L"BUTTON", L"＋ 录入监测数据", BS_OWNERDRAW,
                          SIDE_W + 730, 20, 200, 36, ID_QUICKADD, hFontBold);
    /* 分隔线由 WM_PAINT 卡片绘制，不再使用蚀刻线控件 */

    hList = CreateWindowW(WC_LISTVIEWW, NULL,
                          WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                          PX(SIDE_W + 22), PX(86), PX(920), PX(448), hwnd, (HMENU)ID_LIST, hInst, NULL);
    SendMessageW(hList, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessageW(hList, LVM_SETEXTENDEDLISTVIEWSTYLE, 0,
                 LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    if (!g_header_orig_proc) {
        HWND hHead = (HWND)SendMessageW(hList, LVM_GETHEADER, 0, 0);
        if (hHead) {
            SendMessageW(hHead, WM_SETFONT, (WPARAM)hFontBold, TRUE);
            g_header_orig_proc = (WNDPROC)SetWindowLongPtrW(hHead, GWLP_WNDPROC,
                                                            (LONG_PTR)HeaderProc);
        }
    }

    hFrame = make_ctrl(hwnd, L"STATIC", L"操作区", SS_LEFT,
                       SIDE_W + 34, 554, 200, 24, 3633, hFontBold);

    for (i = 0; i < 3; ++i) {
        hLbl[i] = make_ctrl(hwnd, L"STATIC", L"", SS_LEFT,
                            SIDE_W + 30 + i * 228, 574, 56, 24, ID_LBL0 + i, hFont);
        hEdt[i] = make_ctrl(hwnd, L"EDIT", L"", ES_AUTOHSCROLL,
                            SIDE_W + 88 + i * 228, 570, 156, 26, ID_EDT0 + i, hFont);
    }
    for (i = 0; i < 2; ++i)
        hCmb[i] = make_ctrl(hwnd, L"COMBOBOX", NULL, CBS_DROPDOWNLIST | WS_VSCROLL,
                            SIDE_W + 88 + i * 228, 570, 156, 170, ID_CMB0 + i, hFont);
    for (i = 0; i < 4; ++i)
        hAct[i] = make_ctrl(hwnd, L"BUTTON", L"", BS_OWNERDRAW,
                            SIDE_W + 30 + i * 130, 500, 120, 30, ID_ACT0 + i,
                            i == 0 ? hFontBold : hFont);
    hTimeLbl = make_ctrl(hwnd, L"STATIC", L"时间(可留空):", SS_LEFT,
                         SIDE_W + 560, 646, 110, 24, 3640, hFont);
    hTimeEdt = make_ctrl(hwnd, L"EDIT", L"", ES_AUTOHSCROLL,
                         SIDE_W + 672, 642, 200, 26, 3641, hFont);

    hStatus = make_ctrl(hwnd, L"STATIC", L"", SS_LEFT,
                         SIDE_W + 30, 710, 916, 24, ID_STATUSB, hFont);

    SendMessageW(hList, LVM_SETBKCOLOR, 0, (LPARAM)C_CARD);
    SendMessageW(hList, LVM_SETTEXTBKCOLOR, 0, (LPARAM)C_CARD);
    SendMessageW(hList, LVM_SETTEXTCOLOR, 0, (LPARAM)C_TXT);

    load_all(&g_data);
    save_all(&g_data);
    render_view();

    ShowWindow(hwnd, nShow);
    UpdateWindow(hwnd);
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
