#pragma once
#include <variant>

enum class EventID : uint8_t{
    keyboard,
    mouseBtn,
    mouseWheel, 
    mouseMove,
    error
};

enum class Press : uint8_t{
    down,
    up
};

#pragma pack(push, 1)

struct KeyEvent{
    int32_t keycode;
    Press down;
};


struct MouseBtnEvent{
    uint8_t button;
    uint8_t clicks; 
    Press down; 
    float x; 
    float y; 
};

struct MouseWheelEvent{
    float scroll_y;
};

struct MouseMovement{
    float mouse_x;
    float mouse_y;
};

#pragma pack(pop)
using EventData = std::variant<
    KeyEvent,
    MouseBtnEvent,
    MouseWheelEvent,
    MouseMovement
>;

#pragma pack(push, 1)
struct InputEvent{
    EventID type = EventID::error;
    EventData data;
};
#pragma pack(pop)




