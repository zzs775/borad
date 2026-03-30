// drawing.h - Drawing data structures and function declarations
#pragma once

#include <windows.h>
#include <vector>

// DrawMode: LINE for line segments, RECTANGLE for rectangles
enum DrawMode {
    DRAW_LINE,
    DRAW_RECTANGLE
};

// Shape: stores one completed drawing operation
struct Shape {
    DrawMode type;      // shape type
    POINT startPt;      // start point
    POINT endPt;        // end point
    COLORREF color;     // pen color (RGB)
    int penWidth;       // pen width in pixels
};

// DrawingManager: manages all drawing state and operations
// - Maintains shape history for redraw and undo
// - Handles mouse interaction (down/move/up)
// - Double-buffered rendering to avoid flicker
class DrawingManager {
public:
    DrawingManager();
    ~DrawingManager();

    void SetMode(DrawMode mode);
    void SetColor(COLORREF color);
    void SetPenWidth(int width);
    DrawMode GetMode() const;
    COLORREF GetColor() const;
    int GetPenWidth() const;

    // Mouse event handlers
    void OnMouseDown(int x, int y);
    void OnMouseMove(HWND hWnd, int x, int y);
    void OnMouseUp(HWND hWnd, int x, int y);

    // Rendering and operations
    void Render(HWND hWnd, HDC hdc);
    void Undo();
    void Clear();
    bool IsDrawing() const;

private:
    void DrawShape(HDC hdc, const Shape& shape);
    void DrawPreview(HDC hdc, const Shape& shape);

    std::vector<Shape> m_shapes;    // confirmed shape history
    DrawMode m_currentMode;         // current drawing mode
    COLORREF m_currentColor;        // current pen color
    int m_penWidth;                 // current pen width
    bool m_isDrawing;               // is currently drawing
    POINT m_startPoint;             // current draw start point
    POINT m_currentPoint;           // current mouse position (for preview)
};
