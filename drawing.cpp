// ==========================================
// drawing.cpp
// 
// DrawingManager implementation:
// - Mouse event handling (down/move/up)
// - Double-buffered rendering (no flicker)
// - Shape drawing (line, rectangle)
// - Undo and clear operations
// ==========================================

#include "drawing.h"
#include "resource.h"

// Constructor: default mode = line, black color, 2px width
DrawingManager::DrawingManager()
    : m_currentMode(DRAW_LINE)
    , m_currentColor(RGB(0, 0, 0))
    , m_penWidth(2)
    , m_isDrawing(false)
{
    m_startPoint.x = 0;
    m_startPoint.y = 0;
    m_currentPoint.x = 0;
    m_currentPoint.y = 0;
}

DrawingManager::~DrawingManager() {}

// --- Setters/Getters ---
void DrawingManager::SetMode(DrawMode mode) { m_currentMode = mode; }
void DrawingManager::SetColor(COLORREF color) { m_currentColor = color; }
void DrawingManager::SetPenWidth(int width) { m_penWidth = width; }
DrawMode DrawingManager::GetMode() const { return m_currentMode; }
COLORREF DrawingManager::GetColor() const { return m_currentColor; }
int DrawingManager::GetPenWidth() const { return m_penWidth; }
bool DrawingManager::IsDrawing() const { return m_isDrawing; }

// ==========================================
// OnMouseDown
// Record start point, enter drawing state.
// The caller should call SetCapture(hWnd) to ensure
// mouse messages are received even if the cursor leaves the window.
// ==========================================
void DrawingManager::OnMouseDown(int x, int y)
{
    m_isDrawing = true;
    m_startPoint.x = x;
    m_startPoint.y = y;
    m_currentPoint = m_startPoint;
}

// ==========================================
// OnMouseMove
// Only responds while drawing. Updates current mouse position
// and triggers WM_PAINT via InvalidateRect for real-time preview.
// We don't draw directly here; instead we invalidate the window
// so WM_PAINT handles all drawing uniformly, avoiding artifacts.
// ==========================================
void DrawingManager::OnMouseMove(HWND hWnd, int x, int y)
{
    if (!m_isDrawing) return;
    m_currentPoint.x = x;
    m_currentPoint.y = y;
    InvalidateRect(hWnd, NULL, FALSE);
}

// ==========================================
// OnMouseUp
// Finalize the shape into history, end drawing state.
// Skip zero-size shapes (click without drag).
// ==========================================
void DrawingManager::OnMouseUp(HWND hWnd, int x, int y)
{
    if (!m_isDrawing) return;

    m_currentPoint.x = x;
    m_currentPoint.y = y;
    m_isDrawing = false;

    // Only record if actually dragged (start != end)
    if (m_startPoint.x != m_currentPoint.x || m_startPoint.y != m_currentPoint.y)
    {
        Shape shape;
        shape.type = m_currentMode;
        shape.startPt = m_startPoint;
        shape.endPt = m_currentPoint;
        shape.color = m_currentColor;
        shape.penWidth = m_penWidth;
        m_shapes.push_back(shape);
    }

    InvalidateRect(hWnd, NULL, FALSE);
}

// ==========================================
// Render - Double-buffered rendering
//
// 1. Create a memory DC and bitmap (back buffer) matching the window size
// 2. Fill the back buffer with white background
// 3. Draw all confirmed shapes on the back buffer
// 4. If currently drawing, draw the preview shape
// 5. BitBlt the back buffer to the front (visible) DC in one operation
// 6. Clean up all GDI resources
//
// The user never sees incremental drawing, only the final composited frame.
// ==========================================
void DrawingManager::Render(HWND hWnd, HDC hdc)
{
    RECT clientRect;
    GetClientRect(hWnd, &clientRect);

    // Drawing area starts below the toolbar
    clientRect.top = TOOLBAR_HEIGHT;

    int width = clientRect.right - clientRect.left;
    int height = clientRect.bottom - clientRect.top;
    if (width <= 0 || height <= 0) return;

    // --- Create back buffer ---
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, width, height);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    // White background
    RECT memRect = { 0, 0, width, height };
    HBRUSH whiteBrush = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(memDC, &memRect, whiteBrush);
    DeleteObject(whiteBrush);

    // Offset: convert window coords to memory DC coords
    // Memory DC origin is (0,0), but drawing area starts at TOOLBAR_HEIGHT
    SetViewportOrgEx(memDC, -clientRect.left, -clientRect.top, NULL);

    // Draw all confirmed shapes
    for (size_t i = 0; i < m_shapes.size(); i++)
    {
        DrawShape(memDC, m_shapes[i]);
    }

    // Draw preview if currently drawing
    if (m_isDrawing)
    {
        Shape preview;
        preview.type = m_currentMode;
        preview.startPt = m_startPoint;
        preview.endPt = m_currentPoint;
        preview.color = m_currentColor;
        preview.penWidth = m_penWidth;
        DrawPreview(memDC, preview);
    }

    // Reset origin
    SetViewportOrgEx(memDC, 0, 0, NULL);

    // --- Blit back buffer to screen ---
    BitBlt(hdc, clientRect.left, clientRect.top, width, height, memDC, 0, 0, SRCCOPY);

    // Cleanup
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

// ==========================================
// DrawShape - draw a confirmed shape
// Uses solid pen (PS_SOLID). Rectangles use hollow brush (NULL_BRUSH).
// ==========================================
void DrawingManager::DrawShape(HDC hdc, const Shape& shape)
{
    HPEN pen = CreatePen(PS_SOLID, shape.penWidth, shape.color);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    switch (shape.type)
    {
    case DRAW_LINE:
        MoveToEx(hdc, shape.startPt.x, shape.startPt.y, NULL);
        LineTo(hdc, shape.endPt.x, shape.endPt.y);
        break;
    case DRAW_RECTANGLE:
        Rectangle(hdc, shape.startPt.x, shape.startPt.y,
            shape.endPt.x, shape.endPt.y);
        break;
    }

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

// ==========================================
// DrawPreview - draw a preview shape with dashed lines
// PS_DASH requires pen width = 1, so we force width to 1 for preview.
// ==========================================
void DrawingManager::DrawPreview(HDC hdc, const Shape& shape)
{
    HPEN pen = CreatePen(PS_DASH, 1, shape.color);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));

    switch (shape.type)
    {
    case DRAW_LINE:
        MoveToEx(hdc, shape.startPt.x, shape.startPt.y, NULL);
        LineTo(hdc, shape.endPt.x, shape.endPt.y);
        break;
    case DRAW_RECTANGLE:
        Rectangle(hdc, shape.startPt.x, shape.startPt.y,
            shape.endPt.x, shape.endPt.y);
        break;
    }

    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);
}

// Undo: remove last shape from history
void DrawingManager::Undo()
{
    if (!m_shapes.empty())
    {
        m_shapes.pop_back();
    }
}

// Clear: remove all shapes
void DrawingManager::Clear()
{
    m_shapes.clear();
}
