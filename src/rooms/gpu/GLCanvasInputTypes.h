#ifndef _GL_CANVAS_INPUT_TYPES_H_
#define _GL_CANVAS_INPUT_TYPES_H_

#include <array>

inline constexpr std::array<float, 5> ROOM_ZOOM_STEPS = {0.5f, 1.0f, 2.0f, 3.0f, 4.0f};

// Selects how WASD maps onto the isometric room axes. Arrow keys always remain
// screen-space camera controls.
enum class GLCanvasDirectionInputMode {
    UpIsNorthEast,
    UpIsNorthWest,
    Landstalker,
    DiagonalChords
};

#endif // _GL_CANVAS_INPUT_TYPES_H_
