#include "Client.hpp"
#include "Frame.h"
#include "Input.h"
#include "PacketHeader.h"
#include "ReceivedPacket.h"
#include "TileUpdate.h"

#include <decode.h> 
#include <boost/asio.hpp>
#include <boost/endian/conversion.hpp>
#include <SDL3/SDL.h>

#include <iostream>
#include <mutex>
#include <queue>
#include <variant>

using boost::asio::ip::tcp;

//Deserialize a full frame and returns the frame.
Frame deserializeFullFrame(const std::vector<uint8_t>& buffer){
    Frame frame;
    size_t offset = 0;

    uint32_t w;
    std::memcpy(&w, buffer.data() + offset, 4);
    offset += 4;

    uint32_t h;
    std::memcpy(&h, buffer.data() + offset, 4);
    offset += 4; 
    
    uint32_t size;
    std::memcpy(&size, buffer.data() + offset, 4);
    offset += 4;

    frame.width = boost::endian::big_to_native(w);
    frame.height = boost::endian::big_to_native(h);
    size = boost::endian::big_to_native(size);
    frame.pixels.resize(size);

    std::memcpy(frame.pixels.data(),buffer.data() + offset, size);

    return frame;
}

// Deserialize the partial tiles and stores into a TileUpdate vector. 
void deserialize(const std::vector<uint8_t>& buffer, std::vector<TileUpdate>& changed){
    if (buffer.size() == 0){
        return;
    }

    size_t offset = 0;
    uint32_t tileCount;
    std::memcpy(&tileCount,buffer.data(),4);
    offset += 4;
    tileCount = boost::endian::big_to_native(tileCount);


    for(uint32_t i = 0; i < tileCount; i++){
        TileUpdate currTile;

        uint32_t dataSize;
        std::memcpy(&dataSize,buffer.data()+offset,4);
        dataSize = boost::endian::big_to_native(dataSize);
        offset += 4;


        std::memcpy(&currTile.tile.x, buffer.data()+offset,4);
        currTile.tile.x = boost::endian::big_to_native(currTile.tile.x);
        offset += 4;


        std::memcpy(&currTile.tile.y, buffer.data()+offset,4);
        currTile.tile.y = boost::endian::big_to_native(currTile.tile.y);
        offset += 4;


        std::memcpy(&currTile.tile.width, buffer.data()+offset,4);
        currTile.tile.width = boost::endian::big_to_native(currTile.tile.width);
        offset += 4;


        std::memcpy(&currTile.tile.height, buffer.data()+offset,4);
        currTile.tile.height = boost::endian::big_to_native(currTile.tile.height);
        offset += 4;


        currTile.pixels.resize(dataSize);
        std::memcpy(currTile.pixels.data(), buffer.data() + offset, dataSize);
        offset += dataSize;

        changed.push_back(currTile);

        
    }
}

//decode the frame data.
std::vector<uint8_t> decodeWebP(int width, int height,const std::vector<uint8_t>& pixelData){
    size_t decodedSize = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
    std::vector<uint8_t> output(decodedSize);

    WebPDecoderConfig config;
    WebPInitDecoderConfig(&config);
    config.output.colorspace = MODE_BGRA;
    config.options.use_threads = 1;
    config.output.u.RGBA.rgba = output.data();
    config.output.u.RGBA.stride = width * 4;
    config.output.u.RGBA.size = decodedSize;
    config.output.is_external_memory = 1;

    VP8StatusCode status = WebPDecode(pixelData.data(),pixelData.size(),&config);

    return output;
    //frame.pixels = std::move(output);
}

// Convert local mouse coordinates to coordinates for the server side.
void convertMouseCoordinates(float localX, float localY, int windowWidth, int windowHeight,
    int remoteWidth, int remoteHeight, float& remoteX, float& remoteY){

// If the other screen is 2 times larger then the location of the mouse must be mulitplied by 2.
// xRemote = xLocal * (remoteWidth / localWidth)
        remoteX = localX * (static_cast<float>(remoteWidth)/ windowWidth);
        remoteY = localY * (static_cast<float>(remoteHeight) / windowHeight);

}

int main() {
    SDL_Window* window = NULL;
    SDL_Renderer* renderer = NULL;
    SDL_FRect rect;
    SDL_Event event;
    int i;
    uint8_t frameID;
    
    std::atomic<bool> running = true;

    std::shared_ptr<ReceivedPacket> latestData;
    std::shared_ptr<ReceivedPacket> fullFrameData;
    InputEvent mm;
    std::queue<InputEvent> keyInputs; //Stores all button presses including mouse and keyboard.
    std::mutex keyInputsMutex;
    int screenWidth = 1366;
    int screenHeight = 768;

    int remoteWidth = 0;
    int remoteHeight = 0;

    // Initialize SDL
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("Couldn't initialize SDL: %s", SDL_GetError());
        return 1;
    }

    // Create window and renderer
    if (!SDL_CreateWindowAndRenderer("myWindowName", 640, 480, SDL_WINDOW_RESIZABLE, &window, &renderer)) {
        SDL_Log("Couldn't create window/renderer: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    //Client client(latestFrame,running,keyInputs,mm,keyInputsMutex);
    Client client(std::ref(running),std::ref(latestData),std::ref(fullFrameData),std::ref(keyInputs),std::ref(mm),std::ref(keyInputsMutex));
    std::thread connect(&Client::run,&client);
    SDL_Texture* texture = nullptr;
    
    MouseMovement move;
    int count = 1;

    
    float x,y;
    SDL_GetMouseState(&x,&y);
    move.mouse_x = x;
    move.mouse_y = y;
    mm.data = move;
    mm.type = EventID::mouseMove;

    while (running){
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                running.store(false);
            }
            InputEvent UserInput;

            if(event.type == SDL_EVENT_KEY_DOWN){
                //if(event.key.repeat == true) continue;
                KeyEvent press;
                press.down = Press::down;
                press.keycode = event.key.key;
                UserInput.data = press;
                UserInput.type = EventID::keyboard;
            }
            else if(event.type == SDL_EVENT_KEY_UP){
                KeyEvent press;
                press.down = Press::up;
                press.keycode = event.key.key;
                UserInput.data = press;
                UserInput.type = EventID::keyboard;
            }
            else if(event.type == SDL_EVENT_MOUSE_WHEEL){
                MouseWheelEvent press;
                press.scroll_y = event.wheel.y;
                UserInput.data = press;
                UserInput.type = EventID::mouseWheel;
            }
            else if(event.type == SDL_EVENT_MOUSE_BUTTON_DOWN){
                MouseBtnEvent press;

                int windowX, windowY;
                SDL_GetWindowSize(window, &windowX, &windowY);
                convertMouseCoordinates(event.button.x,event.button.y,windowX,windowY,remoteWidth,remoteHeight,press.x,press.y);

                press.button = event.button.button;
                press.down = Press::down;
                press.clicks = event.button.clicks;
                UserInput.data = press;
                UserInput.type = EventID::mouseBtn;
            }
            else if(event.type == SDL_EVENT_MOUSE_BUTTON_UP){
                MouseBtnEvent press;

                int windowX, windowY;
                SDL_GetWindowSize(window, &windowX, &windowY);
                convertMouseCoordinates(event.button.x,event.button.y,windowX,windowY,remoteWidth,remoteHeight,press.x,press.y);

                press.button = event.button.button;
                press.down = Press::up;
                press.clicks = event.button.clicks;
                UserInput.data = press;
                UserInput.type = EventID::mouseBtn;
            } 
            else if(event.type == SDL_EVENT_MOUSE_MOTION){
                int windowX, windowY;
                SDL_GetWindowSize(window, &windowX, &windowY);
                convertMouseCoordinates(event.motion.x,event.motion.y,windowX,windowY,remoteWidth,remoteHeight,move.mouse_x,move.mouse_y);
                std::lock_guard<std::mutex> lock(keyInputsMutex);
                mm.data = move;
            }
            else{
                continue;
            }

            if(UserInput.type != EventID::error){
                std::lock_guard<std::mutex> lock(keyInputsMutex);
                keyInputs.push(UserInput);
            }
        }



        auto package = std::atomic_exchange(&fullFrameData,std::shared_ptr<ReceivedPacket>{});
        if(package){ 
            frameID = package->frameID;
            Frame frame = deserializeFullFrame(package->data);
            std::vector<uint8_t> decodedData = decodeWebP(frame.width,frame.height,frame.pixels);
            frame.pixels = std::move(decodedData);
            if(texture == NULL){
                texture = SDL_CreateTexture(renderer,
                            SDL_PIXELFORMAT_BGRA32,
                            SDL_TEXTUREACCESS_STREAMING,
                            frame.width,
                            frame.height);
                remoteWidth = frame.width;
                remoteHeight = frame.height;
            }
            SDL_UpdateTexture(texture, NULL, frame.pixels.data(), frame.width*4);

            SDL_RenderClear(renderer);
            SDL_RenderTexture(renderer,texture,NULL,NULL);
            SDL_RenderPresent(renderer);   
            continue;     
        }

        package = std::atomic_load(&latestData);
        // Package received here. First part is the number of tiles.
        // Decode each tile and store in vector.
        // Process each vector one by one in the update texture part.
        
        if(package){

            if(package->id == headerID::screenData){
            }
                
            else if(package->id == headerID::capture && frameID == package->frameID){
                std::vector<TileUpdate> changed;
                deserialize(package->data,changed);

                if(texture == NULL){
                    texture = SDL_CreateTexture(renderer,
                                SDL_PIXELFORMAT_BGRA32,
                                SDL_TEXTUREACCESS_STREAMING,
                                screenWidth,
                                screenHeight);
                }
                for (const TileUpdate& update : changed){
                    std::vector<uint8_t> decodedData = decodeWebP(update.tile.width,update.tile.height,update.pixels);
                    SDL_Rect rect;
                    rect.x = update.tile.x;
                    rect.y = update.tile.y;
                    rect.w = update.tile.width;
                    rect.h = update.tile.height;

                    SDL_UpdateTexture(texture, &rect, decodedData.data(), update.tile.width*4);
                }
            }
            
            SDL_RenderClear(renderer);
            SDL_RenderTexture(renderer,texture,NULL,NULL);
            SDL_RenderPresent(renderer);            
        }
    }
    client.shutdown();
    connect.join();
    return 0;
}