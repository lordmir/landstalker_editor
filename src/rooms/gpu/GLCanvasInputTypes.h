#ifndef _GL_CANVAS_INPUT_TYPES_H_
#define _GL_CANVAS_INPUT_TYPES_H_

// Selects how WASD maps onto the isometric room axes. Arrow keys always remain
// screen-space camera controls.
enum class GLCanvasDirectionInputMode {
    UpIsNorthEast,
    UpIsNorthWest,
    Landstalker,
    DiagonalChords
};

#endif // _GL_CANVAS_INPUT_TYPES_H_
