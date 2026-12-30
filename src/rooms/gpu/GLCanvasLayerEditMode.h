#ifndef _GL_CANVAS_LAYER_EDIT_MODE_H_
#define _GL_CANVAS_LAYER_EDIT_MODE_H_

#include <rooms/gpu/GLCanvas.h>

// Handles foreground/background tile painting and tile selection workflows.
class GLCanvasLayerEditMode {
public:
    // Binds the mode facade to the shared canvas state it edits.
    explicit GLCanvasLayerEditMode(GLCanvas& canvas);

    // Applies layer-edit keyboard shortcuts such as tool and tile changes.
    bool HandleKeyDown(wxKeyEvent& evt);
    // Tracks hovered map cells and continuous paint/eyedropper actions.
    void HandleMouseMove(const wxMouseEvent& evt);
    // Starts a paint, erase, fill, or pick action on the active layer.
    void HandleLeftDown(const wxMouseEvent& evt);
    // Completes active layer selection, drawing, and move gestures.
    void HandleLeftUp(const wxMouseEvent& evt);
    // Handles alternate layer-edit actions such as sampling or clearing.
    void HandleRightDown(const wxMouseEvent& evt);
    // Clears the layer hover when the pointer leaves the canvas.
    void HandleMouseLeave(const wxMouseEvent& evt);
    // Draws tile cursor, brush, and layer-edit overlays.
    void Render(int width, int height);

private:
    void ContinueStroke(int x, int y);
    // Shared canvas owning room data, tilemap preview state, and renderers.
    GLCanvas& m_canvas;
};

#endif // _GL_CANVAS_LAYER_EDIT_MODE_H_
