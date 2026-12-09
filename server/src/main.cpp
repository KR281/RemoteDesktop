#include <algorithm>
#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <windows.h>


#include <boost/asio.hpp>
#include <SDL3/SDL.h>

#include "frameThread.hpp"
#include "NetworkConfig.h"
#include "networkServ.hpp"




// Global variables.
int ScreenHeight = GetSystemMetrics(SM_CYSCREEN);
int ScreenWidth = GetSystemMetrics(SM_CXSCREEN);

constexpr int MOUSE_LEFT = -1;
constexpr int MOUSE_MIDDLE = -2;
constexpr int MOUSE_RIGHT = -3;



//"https://wiki.libsdl.org/SDL3/SDL_Keycode" for SDL Keycodes
//"https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes" for windows key codes.
const std::unordered_map<SDL_Keycode, UINT> sdlToWindowsKey = {

    // =====================================
    // Letters
    // =====================================

    { SDLK_A, 'A' },
    { SDLK_B, 'B' },
    { SDLK_C, 'C' },
    { SDLK_D, 'D' },
    { SDLK_E, 'E' },
    { SDLK_F, 'F' },
    { SDLK_G, 'G' },
    { SDLK_H, 'H' },
    { SDLK_I, 'I' },
    { SDLK_J, 'J' },
    { SDLK_K, 'K' },
    { SDLK_L, 'L' },
    { SDLK_M, 'M' },
    { SDLK_N, 'N' },
    { SDLK_O, 'O' },
    { SDLK_P, 'P' },
    { SDLK_Q, 'Q' },
    { SDLK_R, 'R' },
    { SDLK_S, 'S' },
    { SDLK_T, 'T' },
    { SDLK_U, 'U' },
    { SDLK_V, 'V' },
    { SDLK_W, 'W' },
    { SDLK_X, 'X' },
    { SDLK_Y, 'Y' },
    { SDLK_Z, 'Z' },

    // =====================================
    // Number row
    // =====================================

    { SDLK_0, '0' },
    { SDLK_1, '1' },
    { SDLK_2, '2' },
    { SDLK_3, '3' },
    { SDLK_4, '4' },
    { SDLK_5, '5' },
    { SDLK_6, '6' },
    { SDLK_7, '7' },
    { SDLK_8, '8' },
    { SDLK_9, '9' },

    // =====================================
    // Shifted number-row symbols
    // =====================================

    { SDLK_EXCLAIM, '1' },
    { SDLK_AT, '2' },
    { SDLK_HASH, '3' },
    { SDLK_DOLLAR, '4' },
    { SDLK_PERCENT, '5' },
    { SDLK_CARET, '6' },
    { SDLK_AMPERSAND, '7' },
    { SDLK_ASTERISK, '8' },
    { SDLK_LEFTPAREN, '9' },
    { SDLK_RIGHTPAREN, '0' },

    // =====================================
    // Punctuation (US QWERTY)
    // =====================================

    { SDLK_GRAVE, VK_OEM_3 },       // `
    { SDLK_TILDE, VK_OEM_3 },       // ~

    { SDLK_MINUS, VK_OEM_MINUS },   // -
    { SDLK_UNDERSCORE, VK_OEM_MINUS }, // _

    { SDLK_EQUALS, VK_OEM_PLUS },   // =
    { SDLK_PLUS, VK_OEM_PLUS },     // +

    { SDLK_LEFTBRACKET, VK_OEM_4 }, // [
    { SDLK_LEFTBRACE, VK_OEM_4 },   // {

    { SDLK_RIGHTBRACKET, VK_OEM_6 }, // ]
    { SDLK_RIGHTBRACE, VK_OEM_6 },   // }

    { SDLK_BACKSLASH, VK_OEM_5 },   // "\" -> Put in quotation or else it isnt commented.
    { SDLK_PIPE, VK_OEM_5 },        // |

    { SDLK_SEMICOLON, VK_OEM_1 },   // ;
    { SDLK_COLON, VK_OEM_1 },       // :

    { SDLK_APOSTROPHE, VK_OEM_7 },  // '
    { SDLK_DBLAPOSTROPHE, VK_OEM_7 }, // "

    { SDLK_COMMA, VK_OEM_COMMA },   // ,
    { SDLK_LESS, VK_OEM_COMMA },    // <

    { SDLK_PERIOD, VK_OEM_PERIOD }, // .
    { SDLK_GREATER, VK_OEM_PERIOD }, // >

    { SDLK_SLASH, VK_OEM_2 },       // /
    { SDLK_QUESTION, VK_OEM_2 },    // ?

    // =====================================
    // Basic control keys
    // =====================================

    { SDLK_RETURN, VK_RETURN },
    { SDLK_ESCAPE, VK_ESCAPE },
    { SDLK_BACKSPACE, VK_BACK },
    { SDLK_TAB, VK_TAB },
    { SDLK_SPACE, VK_SPACE },
    { SDLK_DELETE, VK_DELETE },

    { SDLK_CAPSLOCK, VK_CAPITAL },

    // =====================================
    // Function keys
    // =====================================

    { SDLK_F1, VK_F1 },
    { SDLK_F2, VK_F2 },
    { SDLK_F3, VK_F3 },
    { SDLK_F4, VK_F4 },
    { SDLK_F5, VK_F5 },
    { SDLK_F6, VK_F6 },
    { SDLK_F7, VK_F7 },
    { SDLK_F8, VK_F8 },
    { SDLK_F9, VK_F9 },
    { SDLK_F10, VK_F10 },
    { SDLK_F11, VK_F11 },
    { SDLK_F12, VK_F12 },

    { SDLK_F13, VK_F13 },
    { SDLK_F14, VK_F14 },
    { SDLK_F15, VK_F15 },
    { SDLK_F16, VK_F16 },
    { SDLK_F17, VK_F17 },
    { SDLK_F18, VK_F18 },
    { SDLK_F19, VK_F19 },
    { SDLK_F20, VK_F20 },
    { SDLK_F21, VK_F21 },
    { SDLK_F22, VK_F22 },
    { SDLK_F23, VK_F23 },
    { SDLK_F24, VK_F24 },

    // =====================================
    // Navigation and editing
    // =====================================

    { SDLK_INSERT, VK_INSERT },
    { SDLK_HOME, VK_HOME },
    { SDLK_END, VK_END },
    { SDLK_PAGEUP, VK_PRIOR },
    { SDLK_PAGEDOWN, VK_NEXT },

    { SDLK_UP, VK_UP },
    { SDLK_DOWN, VK_DOWN },
    { SDLK_LEFT, VK_LEFT },
    { SDLK_RIGHT, VK_RIGHT },

    // =====================================
    // Modifier keys
    // =====================================

    { SDLK_LCTRL, VK_LCONTROL },
    { SDLK_RCTRL, VK_RCONTROL },

    { SDLK_LSHIFT, VK_LSHIFT },
    { SDLK_RSHIFT, VK_RSHIFT },

    { SDLK_LALT, VK_LMENU },
    { SDLK_RALT, VK_RMENU },

    { SDLK_LGUI, VK_LWIN },
    { SDLK_RGUI, VK_RWIN },

    // =====================================
    // Other keyboard keys
    // =====================================

    //{ SDLK_PRINTSCREEN, VK_SNAPSHOT }, // May not want print screen for safety
    { SDLK_SCROLLLOCK, VK_SCROLL },
    { SDLK_PAUSE, VK_PAUSE },
    { SDLK_NUMLOCKCLEAR, VK_NUMLOCK },
    { SDLK_APPLICATION, VK_APPS },

    // =====================================
    // Numeric keypad
    // =====================================

    { SDLK_KP_0, VK_NUMPAD0 },
    { SDLK_KP_1, VK_NUMPAD1 },
    { SDLK_KP_2, VK_NUMPAD2 },
    { SDLK_KP_3, VK_NUMPAD3 },
    { SDLK_KP_4, VK_NUMPAD4 },
    { SDLK_KP_5, VK_NUMPAD5 },
    { SDLK_KP_6, VK_NUMPAD6 },
    { SDLK_KP_7, VK_NUMPAD7 },
    { SDLK_KP_8, VK_NUMPAD8 },
    { SDLK_KP_9, VK_NUMPAD9 },

    { SDLK_KP_MULTIPLY, VK_MULTIPLY },
    { SDLK_KP_PLUS, VK_ADD },
    { SDLK_KP_MINUS, VK_SUBTRACT },
    { SDLK_KP_DIVIDE, VK_DIVIDE },
    { SDLK_KP_PERIOD, VK_DECIMAL },
    { SDLK_KP_ENTER, VK_RETURN }
};

//windows virtual keys are shown as UINT values.
UINT GetWindowsKey(SDL_Keycode key){
    auto it = sdlToWindowsKey.find(key);
    if (it != sdlToWindowsKey.end())
        return it->second;
    return 0;
}

//Injects the keyboard button presses. 
void injectKeyInput(const KeyEvent& key, std::unordered_set<int>& pressedButtons){
    UINT vkCode = GetWindowsKey(key.keycode);

    if (vkCode == 0){

        return;
    }

    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = vkCode;

    if (key.down == Press::up){
        input.ki.dwFlags = KEYEVENTF_KEYUP;
        pressedButtons.erase(vkCode);
    }
    else{
        pressedButtons.insert(vkCode);
    }

    SendInput(1,&input, sizeof(INPUT));
    
}

// Have to normalize for absolute valies according to the MOUSEINPUT structure. 
// https://learn.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-mouseinput
void normalizeXY(int x, int y, LONG& xClick, LONG& yClick){
    xClick = static_cast<LONG>(x * 65535.0f / (ScreenWidth -1));
    yClick = static_cast<LONG>(y * 65535.0f / (ScreenHeight - 1));
}

//Injects mouse button inputs.
void injectMouseButton(const MouseBtnEvent& click, std::unordered_set<int>& pressedButtons){
    INPUT input{};
    input.type = INPUT_MOUSE;
    normalizeXY(click.x,click.y,input.mi.dx,input.mi.dy);

    switch (click.button){
        case SDL_BUTTON_LEFT:
            input.mi.dwFlags = 
            (click.down == Press::down) ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
            break;
        case SDL_BUTTON_MIDDLE:
            input.mi.dwFlags = 
            (click.down == Press::down) ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP;
            break;
        case SDL_BUTTON_RIGHT:
            input.mi.dwFlags = 
            (click.down == Press::down) ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP;
            break;
        default:
            return;
    }
    SendInput(1,&input, sizeof(INPUT));

    int buttonCode;
    switch (click.button){
        case SDL_BUTTON_LEFT:
            buttonCode = MOUSE_LEFT;
            break;
        case SDL_BUTTON_MIDDLE:
            buttonCode = MOUSE_RIGHT;
            break;
        case SDL_BUTTON_RIGHT:
            buttonCode = MOUSE_RIGHT;
            break;
        default:
            break;
    }
    if (click.down == Press::down){
        pressedButtons.insert(buttonCode);
    } 
    else{
        pressedButtons.erase(buttonCode);
    }
}

//Injects mouse movements
void injectMouseMove(const MouseMovement& mouse){
    INPUT input{};
    input.type = INPUT_MOUSE;
    normalizeXY(mouse.mouse_x,mouse.mouse_y,input.mi.dx,input.mi.dy);

    input.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE;
    if(Config::ENABLE_MOUSE_MOVEMENT){
        SendInput(1,&input, sizeof(INPUT));
    }
    
}

//Windows expects wheel delta units so multiply the SDL value with the wheel delta.
void injectMouseWheel(const MouseWheelEvent& mouse){
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = MOUSEEVENTF_WHEEL;

    LONG delta = static_cast<LONG>(mouse.scroll_y * WHEEL_DELTA);
    input.mi.mouseData = delta;
    SendInput(1,&input, sizeof(INPUT));
}

// Gets an InputEvent and determines what type of input there is. Then it sends the input
// to the correct inject function for handling.
void HandleInput(const InputEvent& res, std::unordered_set<int>& pressedButtons){
    switch(res.type){
        case EventID::keyboard: {
            auto& event = std::get<KeyEvent>(res.data);
            injectKeyInput(event, pressedButtons);
            break;
        }
        case EventID::mouseBtn: {
            auto& event = std::get<MouseBtnEvent>(res.data);
            injectMouseButton(event, pressedButtons);
            break;
        }
        case EventID::mouseWheel:{
            auto& event = std::get<MouseWheelEvent>(res.data);
            injectMouseWheel(event);
            break;
        }
        case EventID::mouseMove:{
            auto& event = std::get<MouseMovement>(res.data);
            injectMouseMove(event);
            break;
        }
        default:
            break;
    }
}

// Clears any inputs that are currently pressed down. 
// Use to make sure no keys are stuck pressed.
void clearInput(std::unordered_set<int>& pressedButtons){
    for(const int& button: pressedButtons){
        INPUT input{};
        switch(button){
            case MOUSE_LEFT:
                input.type = INPUT_MOUSE;
                input.mi.dwFlags = MOUSEEVENTF_LEFTUP;
                break;
            case MOUSE_MIDDLE:
                input.type = INPUT_MOUSE;
                input.mi.dwFlags = MOUSEEVENTF_MIDDLEUP;
                break;
            case MOUSE_RIGHT:
                input.type = INPUT_MOUSE;
                input.mi.dwFlags = MOUSEEVENTF_RIGHTUP;
                break;
            default:
                input.type = INPUT_KEYBOARD;
                input.ki.dwFlags = KEYEVENTF_KEYUP;
                input.ki.wVk = button;
                break;
        }
        SendInput(1,&input, sizeof(INPUT));
    }
}

int main() {
    SDL_Event event;
    uint8_t frameID = 0;
    
    std::atomic<bool> running = true;
    std::atomic<bool> endFrame = false;

    std::shared_ptr<const std::vector<uint8_t>> latestFrame;
    std::shared_ptr<const std::vector<uint8_t>> latestFullFrame;
    std::shared_ptr<const InputEvent> latestMouse;

    std::queue<InputEvent> networkInputQueue;
    std::queue<InputEvent> mainInputQueue;
    std::mutex KeyInputsMutex;
    std::unordered_set<int> pressedButtons;


    frameThread frame(std::ref(latestFrame),std::ref(latestFullFrame),std::ref(endFrame));
    
    networkServ Server(std::ref(running),
                        std::ref(latestFrame),
                        std::ref(latestFullFrame), 
                        std::ref(latestMouse),
                        std::ref(networkInputQueue),
                        std::ref(KeyInputsMutex));

    std::thread Frames(&frameThread::run,&frame);
    std::thread connect(&networkServ::run,&Server);


    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running.store(false);
            }
        }

        {
            std::lock_guard<std::mutex> lock(KeyInputsMutex);
            mainInputQueue.swap(networkInputQueue);
        }
        auto mouse = std::atomic_exchange(&latestMouse,std::shared_ptr<const InputEvent>{});
        if (mouse){
            HandleInput(*mouse, pressedButtons);
        }

        while(!mainInputQueue.empty()){
            InputEvent res = mainInputQueue.front();
            mainInputQueue.pop();
            HandleInput(res, pressedButtons);
        }

    }
    endFrame.store(true);
    Server.shutdown();
    Frames.join();
    connect.join();
    clearInput(pressedButtons);
    return 0;
}