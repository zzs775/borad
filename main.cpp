// ==========================================
// main.cpp - Win32 Drawing Board Application (Enhanced UI)
//
// Features:
// - Gradient toolbar with shadow effect
// - Owner-drawn buttons with hover tracking, rounded corners, and icons
// - Preset color palette with quick-select swatches
// - Status bar showing current tool, color, and pen width
// - Custom font (Segoe UI) for modern look
// - Keyboard shortcut: Ctrl+Z for undo
//
// Pure Win32 API, no frameworks.
// ==========================================

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <windowsx.h>   // GET_X_LPARAM, GET_Y_LPARAM (signed coords)
#include "drawing.h"
#include "resource.h"

// ==========================================
// Color palette & theme constants
// ==========================================

// Preset color palette - 12 popular colors for quick access
static const COLORREF g_presetColors[NUM_PRESET_COLORS] = {
    RGB(0,   0,   0),       // black
    RGB(255, 255, 255),      // white
    RGB(229, 57,  53),       // red
    RGB(244, 143, 177),      // pink
    RGB(255, 152, 0),        // orange
    RGB(255, 235, 59),       // yellow
    RGB(76,  175, 80),       // green
    RGB(0,   188, 212),      // cyan
    RGB(33,  150, 243),      // blue
    RGB(103, 58,  183),      // purple
    RGB(121, 85,  72),       // brown
    RGB(158, 158, 158),      // gray
};

// Theme colors
#define CLR_TOOLBAR_TOP         RGB(252, 252, 255)
#define CLR_TOOLBAR_BOT         RGB(235, 238, 245)
#define CLR_TOOLBAR_SHADOW1     RGB(200, 205, 215)
#define CLR_TOOLBAR_SHADOW2     RGB(220, 223, 230)
#define CLR_STATUS_BG           RGB(240, 242, 248)
#define CLR_STATUS_TEXT         RGB(100, 105, 120)
#define CLR_BTN_NORMAL_TOP      RGB(255, 255, 255)
#define CLR_BTN_NORMAL_BOT      RGB(242, 243, 248)
#define CLR_BTN_HOVER_TOP       RGB(232, 240, 255)
#define CLR_BTN_HOVER_BOT       RGB(215, 228, 252)
#define CLR_BTN_ACTIVE_TOP      RGB(200, 220, 255)
#define CLR_BTN_ACTIVE_BOT      RGB(175, 205, 250)
#define CLR_BTN_PRESSED_TOP     RGB(180, 200, 235)
#define CLR_BTN_PRESSED_BOT     RGB(160, 185, 225)
#define CLR_BTN_BORDER          RGB(195, 200, 210)
#define CLR_BTN_ACTIVE_BORDER   RGB(60, 120, 215)
#define CLR_BTN_TEXT            RGB(45, 50, 60)
#define CLR_CANVAS_BG           RGB(255, 255, 255)
#define CLR_SEPARATOR           RGB(205, 210, 220)

// ==========================================
// Global variables
// ==========================================
static DrawingManager g_drawMgr;
static HINSTANCE g_hInstance = NULL;
static HFONT g_hFont = NULL;           // main UI font
static HFONT g_hFontSmall = NULL;      // small font for status bar
static HFONT g_hFontIcon = NULL;       // icon font (Segoe UI Symbol)

// Toolbar button handles
static HWND g_btnLine = NULL;
static HWND g_btnRect = NULL;
static HWND g_btnClear = NULL;
static HWND g_btnUndo = NULL;
static HWND g_btnColor = NULL;
static HWND g_btnWidth[4] = { NULL };
static HWND g_btnPresetColor[NUM_PRESET_COLORS] = { NULL };

// Hover state tracking per button (HWND of currently hovered button)
static HWND g_hoveredBtn = NULL;

// Window class name and title
static const WCHAR CLASS_NAME[] = L"DrawingBoardClass";
// Title: "Simple Drawing Board - Win32 GDI" in Chinese
static const WCHAR WINDOW_TITLE[] = L"\x7B80\x6613\x753B\x677F - Win32 GDI";

// Forward declarations
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK BtnSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
void CreateToolbarButtons(HWND hParent);
void UpdateToolbarState(HWND hWnd);
void ShowColorDialog(HWND hWnd);
void DrawOwnerButton(DRAWITEMSTRUCT* dis);
void DrawStatusBar(HWND hWnd, HDC hdc);
void DrawToolbarBackground(HDC hdc, int width);

// ==========================================
// GDI helper: draw a vertical gradient fill rectangle
// top color -> bottom color, smooth linear interpolation
// ==========================================
static void GradientFillRect(HDC hdc, const RECT* rc, COLORREF top, COLORREF bot)
{
    int h = rc->bottom - rc->top;
    if (h <= 0) return;

    for (int y = 0; y < h; y++)
    {
        // Linear interpolation between top and bottom color
        int r = GetRValue(top) + (GetRValue(bot) - GetRValue(top)) * y / h;
        int g = GetGValue(top) + (GetGValue(bot) - GetGValue(top)) * y / h;
        int b = GetBValue(top) + (GetBValue(bot) - GetBValue(top)) * y / h;

        HPEN pen = CreatePen(PS_SOLID, 1, RGB(r, g, b));
        HPEN oldPen = (HPEN)SelectObject(hdc, pen);
        MoveToEx(hdc, rc->left, rc->top + y, NULL);
        LineTo(hdc, rc->right, rc->top + y);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);
    }
}

// ==========================================
// GDI helper: draw a rounded rectangle with gradient fill
// ==========================================
static void GradientRoundRect(HDC hdc, const RECT* rc, COLORREF top, COLORREF bot,
    int rx, int ry, COLORREF borderColor, int borderWidth)
{
    // Create a clip region for rounded corners
    HRGN rgn = CreateRoundRectRgn(rc->left, rc->top, rc->right + 1, rc->bottom + 1, rx, ry);
    SelectClipRgn(hdc, rgn);

    // Fill with gradient
    GradientFillRect(hdc, rc, top, bot);

    // Reset clip
    SelectClipRgn(hdc, NULL);
    DeleteObject(rgn);

    // Draw border
    HPEN pen = CreatePen(PS_SOLID, borderWidth, borderColor);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    RoundRect(hdc, rc->left, rc->top, rc->right, rc->bottom, rx, ry);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

// ==========================================
// Button subclass procedure for hover tracking
// We subclass each button to detect WM_MOUSEMOVE and WM_MOUSELEAVE
// so we can paint hover effects in WM_DRAWITEM.
// ==========================================
LRESULT CALLBACK BtnSubclassProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
    switch (msg)
    {
    case WM_MOUSEMOVE:
    {
        if (g_hoveredBtn != hWnd)
        {
            g_hoveredBtn = hWnd;
            InvalidateRect(hWnd, NULL, FALSE);

            // Request WM_MOUSELEAVE notification
            TRACKMOUSEEVENT tme = {};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = hWnd;
            TrackMouseEvent(&tme);
        }
        break;
    }
    case WM_MOUSELEAVE:
    {
        if (g_hoveredBtn == hWnd)
        {
            g_hoveredBtn = NULL;
            InvalidateRect(hWnd, NULL, FALSE);
        }
        break;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(hWnd, BtnSubclassProc, uIdSubclass);
        break;
    }
    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

// ==========================================
// Helper: create a single owner-drawn button with hover subclass
// ==========================================
static HWND CreateToolBtn(HWND hParent, const WCHAR* text, int id, int x, int y, int w, int h)
{
    HWND btn = CreateWindowExW(
        0, L"BUTTON", text,
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        x, y, w, h,
        hParent,
        (HMENU)(INT_PTR)id,
        g_hInstance, NULL
    );
    if (btn)
    {
        // Subclass for hover tracking
        SetWindowSubclass(btn, BtnSubclassProc, (UINT_PTR)id, 0);
    }
    return btn;
}

// ==========================================
// WinMain - Application entry point
// ==========================================
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance,
    LPSTR lpCmdLine, int nCmdShow)
{
    g_hInstance = hInstance;

    // Create fonts for the UI
    g_hFont = CreateFontW(
        -14, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    g_hFontSmall = CreateFontW(
        -12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI"
    );
    g_hFontIcon = CreateFontW(
        -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI Symbol"
    );

    // Register window class
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_CROSS);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = CLASS_NAME;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);

    if (!RegisterClassExW(&wc))
    {
        MessageBoxW(NULL, L"Window class registration failed!", L"Error", MB_ICONERROR);
        return -1;
    }

    // Create main window
    HWND hWnd = CreateWindowExW(
        0,
        CLASS_NAME,
        WINDOW_TITLE,
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        1100, 750,
        NULL, NULL,
        hInstance,
        NULL
    );

    if (!hWnd)
    {
        MessageBoxW(NULL, L"Window creation failed!", L"Error", MB_ICONERROR);
        return -1;
    }

    ShowWindow(hWnd, nCmdShow);
    UpdateWindow(hWnd);

    // Message loop
    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0))
    {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    // Cleanup fonts
    if (g_hFont) DeleteObject(g_hFont);
    if (g_hFontSmall) DeleteObject(g_hFontSmall);
    if (g_hFontIcon) DeleteObject(g_hFontIcon);

    return (int)msg.wParam;
}

// ==========================================
// CreateToolbarButtons - Build the enhanced toolbar
//
// Layout: [Line] [Rect] | [Color] [12 color swatches] | [1px 2px 3px 5px] | [Undo] [Clear]
// ==========================================
void CreateToolbarButtons(HWND hParent)
{
    int x = TOOLBAR_MARGIN + 4;
    int y = (TOOLBAR_HEIGHT - TOOLBAR_BTN_HEIGHT) / 2;
    int sy = (TOOLBAR_HEIGHT - COLOR_SWATCH_SIZE) / 2; // vertical center for swatches

    // --- Drawing tool buttons ---
    // \x2571 = diagonal line symbol, use plain text
    g_btnLine = CreateToolBtn(hParent, L"\x7EBF\x6BB5", ID_TOOL_LINE,
        x, y, TOOLBAR_BTN_WIDTH, TOOLBAR_BTN_HEIGHT);
    x += TOOLBAR_BTN_WIDTH + TOOLBAR_MARGIN;

    g_btnRect = CreateToolBtn(hParent, L"\x77E9\x5F62", ID_TOOL_RECT,
        x, y, TOOLBAR_BTN_WIDTH, TOOLBAR_BTN_HEIGHT);
    x += TOOLBAR_BTN_WIDTH + TOOLBAR_MARGIN;

    x += 8; // visual separator space

    // --- Color picker button ---
    g_btnColor = CreateToolBtn(hParent, L"\x989C\x8272", ID_TOOL_COLOR,
        x, y, TOOLBAR_BTN_WIDTH, TOOLBAR_BTN_HEIGHT);
    x += TOOLBAR_BTN_WIDTH + TOOLBAR_MARGIN;

    // --- Preset color palette ---
    for (int i = 0; i < NUM_PRESET_COLORS; i++)
    {
        g_btnPresetColor[i] = CreateToolBtn(hParent, L"",
            ID_COLOR_BASE + i,
            x, sy, COLOR_SWATCH_SIZE, COLOR_SWATCH_SIZE);
        x += COLOR_SWATCH_SIZE + 3;
    }

    x += 8; // visual separator space

    // --- Pen width buttons ---
    g_btnWidth[0] = CreateToolBtn(hParent, L"1", ID_TOOL_WIDTH_1, x, y, 36, TOOLBAR_BTN_HEIGHT);
    x += 36 + TOOLBAR_MARGIN;
    g_btnWidth[1] = CreateToolBtn(hParent, L"2", ID_TOOL_WIDTH_2, x, y, 36, TOOLBAR_BTN_HEIGHT);
    x += 36 + TOOLBAR_MARGIN;
    g_btnWidth[2] = CreateToolBtn(hParent, L"3", ID_TOOL_WIDTH_3, x, y, 36, TOOLBAR_BTN_HEIGHT);
    x += 36 + TOOLBAR_MARGIN;
    g_btnWidth[3] = CreateToolBtn(hParent, L"5", ID_TOOL_WIDTH_5, x, y, 36, TOOLBAR_BTN_HEIGHT);
    x += 36 + TOOLBAR_MARGIN;

    x += 8; // visual separator space

    // --- Undo and Clear buttons ---
    g_btnUndo = CreateToolBtn(hParent, L"\x64A4\x9500", ID_TOOL_UNDO,
        x, y, TOOLBAR_BTN_WIDTH, TOOLBAR_BTN_HEIGHT);
    x += TOOLBAR_BTN_WIDTH + TOOLBAR_MARGIN;
    g_btnClear = CreateToolBtn(hParent, L"\x6E05\x5C4F", ID_TOOL_CLEAR,
        x, y, TOOLBAR_BTN_WIDTH, TOOLBAR_BTN_HEIGHT);
}

// ==========================================
// UpdateToolbarState - repaint all interactive buttons
// ==========================================
void UpdateToolbarState(HWND hWnd)
{
    InvalidateRect(g_btnLine, NULL, FALSE);
    InvalidateRect(g_btnRect, NULL, FALSE);
    InvalidateRect(g_btnColor, NULL, FALSE);
    for (int i = 0; i < 4; i++)
        InvalidateRect(g_btnWidth[i], NULL, FALSE);
    for (int i = 0; i < NUM_PRESET_COLORS; i++)
        InvalidateRect(g_btnPresetColor[i], NULL, FALSE);

    // Repaint status bar too
    RECT rc;
    GetClientRect(hWnd, &rc);
    RECT statusRect = { 0, rc.bottom - STATUSBAR_HEIGHT, rc.right, rc.bottom };
    InvalidateRect(hWnd, &statusRect, FALSE);
}

// ==========================================
// ShowColorDialog - system color picker
// ==========================================
void ShowColorDialog(HWND hWnd)
{
    static COLORREF customColors[16] = { 0 };

    CHOOSECOLORW cc = {};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hWnd;
    cc.lpCustColors = customColors;
    cc.rgbResult = g_drawMgr.GetColor();
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;

    if (ChooseColorW(&cc))
    {
        g_drawMgr.SetColor(cc.rgbResult);
        HWND hParent = GetParent(g_btnColor);
        if (hParent) UpdateToolbarState(hParent);
    }
}

// ==========================================
// DrawOwnerButton - Enhanced custom button painting
//
// Features:
// - Gradient fill background
// - Hover highlight effect (tracked via subclass)
// - Active/selected state with accent border
// - Icon-style pen width indicators (line thickness preview)
// - Color swatch buttons for preset palette
// ==========================================
void DrawOwnerButton(DRAWITEMSTRUCT* dis)
{
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id = dis->CtlID;
    bool isHovered = (dis->hwndItem == g_hoveredBtn);
    bool isPressed = (dis->itemState & ODS_SELECTED) != 0;

    // --- Check if this is a preset color swatch button ---
    if (id >= ID_COLOR_BASE && id < ID_COLOR_BASE + NUM_PRESET_COLORS)
    {
        int colorIdx = id - ID_COLOR_BASE;
        COLORREF swatchColor = g_presetColors[colorIdx];
        bool isCurrentColor = (swatchColor == g_drawMgr.GetColor());

        // Draw swatch background
        HBRUSH swBrush = CreateSolidBrush(swatchColor);
        RECT inner = { rc.left + 1, rc.top + 1, rc.right - 1, rc.bottom - 1 };
        FillRect(hdc, &inner, swBrush);
        DeleteObject(swBrush);

        // Border: thick accent if this is the current color, thin gray otherwise
        COLORREF borderClr = isCurrentColor ? CLR_BTN_ACTIVE_BORDER : CLR_BTN_BORDER;
        int borderW = isCurrentColor ? 2 : 1;
        if (isHovered && !isCurrentColor) borderClr = RGB(120, 140, 170);

        HPEN pen = CreatePen(PS_SOLID, borderW, borderClr);
        HPEN oldPen = (HPEN)SelectObject(hdc, pen);
        HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 4, 4);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(pen);

        // For white swatch, draw a small inner border so it's visible
        if (swatchColor == RGB(255, 255, 255))
        {
            HPEN innerPen = CreatePen(PS_SOLID, 1, RGB(200, 200, 200));
            HPEN oldP = (HPEN)SelectObject(hdc, innerPen);
            HBRUSH oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
            RoundRect(hdc, rc.left + 2, rc.top + 2, rc.right - 2, rc.bottom - 2, 2, 2);
            SelectObject(hdc, oldB);
            SelectObject(hdc, oldP);
            DeleteObject(innerPen);
        }
        return;
    }

    // --- Regular tool/action buttons ---

    // Check if selected (active tool or active width)
    bool isSelected = false;
    DrawMode mode = g_drawMgr.GetMode();
    int pw = g_drawMgr.GetPenWidth();

    if (id == ID_TOOL_LINE && mode == DRAW_LINE) isSelected = true;
    if (id == ID_TOOL_RECT && mode == DRAW_RECTANGLE) isSelected = true;
    if (id == ID_TOOL_WIDTH_1 && pw == 1) isSelected = true;
    if (id == ID_TOOL_WIDTH_2 && pw == 2) isSelected = true;
    if (id == ID_TOOL_WIDTH_3 && pw == 3) isSelected = true;
    if (id == ID_TOOL_WIDTH_5 && pw == 5) isSelected = true;

    // Choose gradient colors based on state
    COLORREF topColor, botColor, borderColor;
    if (isPressed)
    {
        topColor = CLR_BTN_PRESSED_TOP;
        botColor = CLR_BTN_PRESSED_BOT;
        borderColor = CLR_BTN_ACTIVE_BORDER;
    }
    else if (isSelected)
    {
        topColor = CLR_BTN_ACTIVE_TOP;
        botColor = CLR_BTN_ACTIVE_BOT;
        borderColor = CLR_BTN_ACTIVE_BORDER;
    }
    else if (isHovered)
    {
        topColor = CLR_BTN_HOVER_TOP;
        botColor = CLR_BTN_HOVER_BOT;
        borderColor = RGB(150, 170, 200);
    }
    else
    {
        topColor = CLR_BTN_NORMAL_TOP;
        botColor = CLR_BTN_NORMAL_BOT;
        borderColor = CLR_BTN_BORDER;
    }

    // Draw gradient rounded rectangle
    GradientRoundRect(hdc, &rc, topColor, botColor, 8, 8, borderColor, isSelected ? 2 : 1);

    // --- Pen width buttons: draw a thickness indicator line ---
    if (id == ID_TOOL_WIDTH_1 || id == ID_TOOL_WIDTH_2 ||
        id == ID_TOOL_WIDTH_3 || id == ID_TOOL_WIDTH_5)
    {
        int lineW = 1;
        if (id == ID_TOOL_WIDTH_2) lineW = 2;
        if (id == ID_TOOL_WIDTH_3) lineW = 3;
        if (id == ID_TOOL_WIDTH_5) lineW = 5;

        // Draw a horizontal line sample showing the width
        int cy = (rc.top + rc.bottom) / 2 - 4;
        int cx1 = rc.left + 8;
        int cx2 = rc.right - 8;

        HPEN linePen = CreatePen(PS_SOLID, lineW, CLR_BTN_TEXT);
        HPEN oldPen = (HPEN)SelectObject(hdc, linePen);
        MoveToEx(hdc, cx1, cy, NULL);
        LineTo(hdc, cx2, cy);
        SelectObject(hdc, oldPen);
        DeleteObject(linePen);

        // Draw width number below the line
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, CLR_BTN_TEXT);
        HFONT oldFont = (HFONT)SelectObject(hdc, g_hFontSmall);

        WCHAR numText[8];
        wsprintfW(numText, L"%dpx", lineW);
        RECT textRc = { rc.left, cy + 4, rc.right, rc.bottom };
        DrawTextW(hdc, numText, -1, &textRc, DT_CENTER | DT_TOP | DT_SINGLELINE);
        SelectObject(hdc, oldFont);
        return;
    }

    // --- Color button: show a color swatch + text ---
    if (id == ID_TOOL_COLOR)
    {
        // Draw a rounded color preview square
        RECT colorRect = { rc.left + 8, rc.top + 6, rc.left + 26, rc.bottom - 6 };
        HBRUSH colorBrush = CreateSolidBrush(g_drawMgr.GetColor());

        // Clip to rounded rect for the swatch
        HRGN cRgn = CreateRoundRectRgn(colorRect.left, colorRect.top,
            colorRect.right + 1, colorRect.bottom + 1, 4, 4);
        SelectClipRgn(hdc, cRgn);
        FillRect(hdc, &colorRect, colorBrush);
        SelectClipRgn(hdc, NULL);
        DeleteObject(cRgn);
        DeleteObject(colorBrush);

        // Swatch border
        HPEN swPen = CreatePen(PS_SOLID, 1, RGB(160, 165, 175));
        HPEN oldPen = (HPEN)SelectObject(hdc, swPen);
        HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
        RoundRect(hdc, colorRect.left, colorRect.top, colorRect.right, colorRect.bottom, 4, 4);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(swPen);

        // Shift text area to the right of the swatch
        rc.left += 30;
    }

    // --- Draw button text ---
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, CLR_BTN_TEXT);
    HFONT oldFont = (HFONT)SelectObject(hdc, g_hFont);

    WCHAR text[32];
    GetWindowTextW(dis->hwndItem, text, 32);
    DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
}

// ==========================================
// DrawToolbarBackground - gradient toolbar with shadow
// ==========================================
void DrawToolbarBackground(HDC hdc, int width)
{
    // Gradient fill from top to bottom
    RECT tbRect = { 0, 0, width, TOOLBAR_HEIGHT };
    GradientFillRect(hdc, &tbRect, CLR_TOOLBAR_TOP, CLR_TOOLBAR_BOT);

    // Two-line shadow at the bottom for depth
    HPEN pen1 = CreatePen(PS_SOLID, 1, CLR_TOOLBAR_SHADOW1);
    HPEN pen2 = CreatePen(PS_SOLID, 1, CLR_TOOLBAR_SHADOW2);

    HPEN oldPen = (HPEN)SelectObject(hdc, pen1);
    MoveToEx(hdc, 0, TOOLBAR_HEIGHT - 2, NULL);
    LineTo(hdc, width, TOOLBAR_HEIGHT - 2);

    SelectObject(hdc, pen2);
    MoveToEx(hdc, 0, TOOLBAR_HEIGHT - 1, NULL);
    LineTo(hdc, width, TOOLBAR_HEIGHT - 1);

    SelectObject(hdc, oldPen);
    DeleteObject(pen1);
    DeleteObject(pen2);

    // Draw subtle vertical separators between button groups
    // Positions: after rect btn, after color swatches, after width btns
    HPEN sepPen = CreatePen(PS_SOLID, 1, CLR_SEPARATOR);
    oldPen = (HPEN)SelectObject(hdc, sepPen);

    // Get button positions to know where to draw separators
    RECT r;
    if (g_btnRect)
    {
        GetWindowRect(g_btnRect, &r);
        POINT pt = { r.right, 0 };
        ScreenToClient(GetParent(g_btnRect), &pt);
        int sx = pt.x + 5;
        MoveToEx(hdc, sx, 10, NULL);
        LineTo(hdc, sx, TOOLBAR_HEIGHT - 12);
    }
    if (g_btnWidth[3])
    {
        GetWindowRect(g_btnWidth[3], &r);
        POINT pt = { r.right, 0 };
        ScreenToClient(GetParent(g_btnWidth[3]), &pt);
        int sx = pt.x + 5;
        MoveToEx(hdc, sx, 10, NULL);
        LineTo(hdc, sx, TOOLBAR_HEIGHT - 12);
    }
    // Separator between color picker and width buttons
    if (g_btnPresetColor[NUM_PRESET_COLORS - 1])
    {
        GetWindowRect(g_btnPresetColor[NUM_PRESET_COLORS - 1], &r);
        POINT pt = { r.right, 0 };
        ScreenToClient(GetParent(g_btnPresetColor[NUM_PRESET_COLORS - 1]), &pt);
        int sx = pt.x + 5;
        MoveToEx(hdc, sx, 10, NULL);
        LineTo(hdc, sx, TOOLBAR_HEIGHT - 12);
    }

    SelectObject(hdc, oldPen);
    DeleteObject(sepPen);
}

// ==========================================
// DrawStatusBar - bottom bar showing current tool info
// ==========================================
void DrawStatusBar(HWND hWnd, HDC hdc)
{
    RECT rc;
    GetClientRect(hWnd, &rc);

    RECT statusRect = { 0, rc.bottom - STATUSBAR_HEIGHT, rc.right, rc.bottom };

    // Background
    HBRUSH bgBrush = CreateSolidBrush(CLR_STATUS_BG);
    FillRect(hdc, &statusRect, bgBrush);
    DeleteObject(bgBrush);

    // Top border line
    HPEN topPen = CreatePen(PS_SOLID, 1, CLR_SEPARATOR);
    HPEN oldPen = (HPEN)SelectObject(hdc, topPen);
    MoveToEx(hdc, 0, statusRect.top, NULL);
    LineTo(hdc, rc.right, statusRect.top);
    SelectObject(hdc, oldPen);
    DeleteObject(topPen);

    // Build status text
    // Tool name
    const WCHAR* toolName = (g_drawMgr.GetMode() == DRAW_LINE) ?
        L"\x5DE5\x5177: \x7EBF\x6BB5" :     // "Tool: Line Segment"
        L"\x5DE5\x5177: \x77E9\x5F62";       // "Tool: Rectangle"

    // Pen width
    WCHAR widthText[32];
    wsprintfW(widthText, L"    \x7EBF\x5BBD: %dpx", g_drawMgr.GetPenWidth());

    // Color info
    COLORREF curColor = g_drawMgr.GetColor();
    WCHAR colorText[64];
    wsprintfW(colorText, L"    \x989C\x8272: RGB(%d, %d, %d)",
        GetRValue(curColor), GetGValue(curColor), GetBValue(curColor));

    // Compose full status string
    WCHAR statusText[256];
    wsprintfW(statusText, L"  %s%s%s", toolName, widthText, colorText);

    // Draw text
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, CLR_STATUS_TEXT);
    HFONT oldFont = (HFONT)SelectObject(hdc, g_hFontSmall);

    RECT textRect = statusRect;
    textRect.left += 8;
    textRect.top += 1;
    DrawTextW(hdc, statusText, -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_LEFT);

    // Draw a small color preview square in the status bar
    int colorPreviewX = textRect.left;
    // Find the position after the text
    SIZE textSize;
    GetTextExtentPoint32W(hdc, statusText, lstrlenW(statusText), &textSize);
    int cpx = textRect.left + textSize.cx + 8;
    int cpy = statusRect.top + (STATUSBAR_HEIGHT - 14) / 2;
    RECT cpRect = { cpx, cpy, cpx + 14, cpy + 14 };

    HBRUSH cBrush = CreateSolidBrush(curColor);
    FillRect(hdc, &cpRect, cBrush);
    DeleteObject(cBrush);

    HPEN cpPen = CreatePen(PS_SOLID, 1, RGB(180, 180, 185));
    HPEN oldP = (HPEN)SelectObject(hdc, cpPen);
    HBRUSH oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    ::Rectangle(hdc, cpRect.left, cpRect.top, cpRect.right, cpRect.bottom);
    SelectObject(hdc, oldB);
    SelectObject(hdc, oldP);
    DeleteObject(cpPen);

    // Keyboard shortcut hint on right side
    const WCHAR* shortcutHint = L"Ctrl+Z \x64A4\x9500  ";  // "Ctrl+Z Undo"
    RECT hintRect = statusRect;
    hintRect.right -= 8;
    SetTextColor(hdc, RGB(160, 165, 175));
    DrawTextW(hdc, shortcutHint, -1, &hintRect, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);

    SelectObject(hdc, oldFont);
}

// ==========================================
// WndProc - Main window message handler
// ==========================================
LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_CREATE:
        CreateToolbarButtons(hWnd);
        UpdateToolbarState(hWnd);
        return 0;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);

        RECT rc;
        GetClientRect(hWnd, &rc);

        // Draw gradient toolbar background
        DrawToolbarBackground(hdc, rc.right);

        // Render canvas content (double-buffered, in drawing.cpp)
        g_drawMgr.Render(hWnd, hdc);

        // Draw status bar
        DrawStatusBar(hWnd, hdc);

        EndPaint(hWnd, &ps);
        return 0;
    }

    // Mouse left button down: start drawing
    case WM_LBUTTONDOWN:
    {
        int x = GET_X_LPARAM(lParam);
        int y = GET_Y_LPARAM(lParam);
        RECT rc;
        GetClientRect(hWnd, &rc);
        // Only in canvas area (between toolbar and status bar)
        if (y > TOOLBAR_HEIGHT && y < rc.bottom - STATUSBAR_HEIGHT)
        {
            g_drawMgr.OnMouseDown(x, y);
            SetCapture(hWnd);
        }
        return 0;
    }

    // Mouse move: real-time preview
    case WM_MOUSEMOVE:
    {
        int x = GET_X_LPARAM(lParam);
        int y = GET_Y_LPARAM(lParam);
        g_drawMgr.OnMouseMove(hWnd, x, y);
        return 0;
    }

    // Mouse left button up: finish drawing
    case WM_LBUTTONUP:
    {
        int x = GET_X_LPARAM(lParam);
        int y = GET_Y_LPARAM(lParam);
        g_drawMgr.OnMouseUp(hWnd, x, y);
        ReleaseCapture();
        return 0;
    }

    // Toolbar button click events
    case WM_COMMAND:
    {
        int cmdId = LOWORD(wParam);

        // Check for preset color button
        if (cmdId >= ID_COLOR_BASE && cmdId < ID_COLOR_BASE + NUM_PRESET_COLORS)
        {
            int idx = cmdId - ID_COLOR_BASE;
            g_drawMgr.SetColor(g_presetColors[idx]);
            UpdateToolbarState(hWnd);
            return 0;
        }

        switch (cmdId)
        {
        case ID_TOOL_LINE:
            g_drawMgr.SetMode(DRAW_LINE);
            UpdateToolbarState(hWnd);
            break;
        case ID_TOOL_RECT:
            g_drawMgr.SetMode(DRAW_RECTANGLE);
            UpdateToolbarState(hWnd);
            break;
        case ID_TOOL_CLEAR:
            g_drawMgr.Clear();
            InvalidateRect(hWnd, NULL, TRUE);
            break;
        case ID_TOOL_UNDO:
            g_drawMgr.Undo();
            InvalidateRect(hWnd, NULL, TRUE);
            break;
        case ID_TOOL_COLOR:
            ShowColorDialog(hWnd);
            break;
        case ID_TOOL_WIDTH_1: g_drawMgr.SetPenWidth(1); UpdateToolbarState(hWnd); break;
        case ID_TOOL_WIDTH_2: g_drawMgr.SetPenWidth(2); UpdateToolbarState(hWnd); break;
        case ID_TOOL_WIDTH_3: g_drawMgr.SetPenWidth(3); UpdateToolbarState(hWnd); break;
        case ID_TOOL_WIDTH_5: g_drawMgr.SetPenWidth(5); UpdateToolbarState(hWnd); break;
        }
        return 0;
    }

    // Keyboard: Ctrl+Z for undo
    case WM_KEYDOWN:
    {
        if (wParam == 'Z' && (GetKeyState(VK_CONTROL) & 0x8000))
        {
            g_drawMgr.Undo();
            InvalidateRect(hWnd, NULL, TRUE);
        }
        return 0;
    }

    // Custom button drawing
    case WM_DRAWITEM:
    {
        DRAWITEMSTRUCT* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis->CtlType == ODT_BUTTON)
        {
            DrawOwnerButton(dis);
            return TRUE;
        }
        break;
    }

    // Window resize: trigger repaint
    case WM_SIZE:
        InvalidateRect(hWnd, NULL, TRUE);
        return 0;

    // Skip default background erasure (we paint everything ourselves)
    case WM_ERASEBKGND:
        return TRUE;

    // Window close
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
