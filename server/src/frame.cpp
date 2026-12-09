
#include <algorithm>
#include <array>
#include <d3d11.h>
#include <iostream>
#include <encode.h>

#include <boost/endian/conversion.hpp>

#include "Frame.h"
#include "frameThread.hpp"
#include "PacketHeader.h"
#include "rectangleData.hpp"
#include "TileUpdate.h"


constexpr uint32_t TILE_SIZE = 128;
frameThread::frameThread(std::shared_ptr<const std::vector<uint8_t>>& latestFrameVal,
             std::shared_ptr<const std::vector<uint8_t>>& latestFullFrameVal,
            std::atomic<bool>& endLoopVal)
    : latestFrame(latestFrameVal),
      latestFullFrame(latestFullFrameVal),
      endLoop(endLoopVal){
    setupData();
    setupTiles();
}

// Set up the data for the frames as well as the size of vectors.
void frameThread::setupData(){
    ScreenHeight = GetSystemMetrics(SM_CYSCREEN);
    ScreenWidth = GetSystemMetrics(SM_CXSCREEN);

    pixels.resize(ScreenWidth * ScreenHeight * 4,0);
    oldPixels.resize(ScreenWidth * ScreenHeight * 4,0);
    partialFrames = 0;

    frameID = 0;
    frame.width = ScreenWidth;
    frame.height = ScreenHeight;

}

// Creates the tiles in a 1D vector
void frameThread::setupTiles(){
    for (uint32_t j = 0; j < ScreenHeight; j += TILE_SIZE){
        for (uint32_t i = 0; i < ScreenWidth; i += TILE_SIZE){
            uint32_t width = (std::min)(TILE_SIZE,ScreenWidth - i);
            uint32_t height = (std::min)(TILE_SIZE, ScreenHeight - j);
            tiles.emplace_back(Tile{i,j,width,height});
        }
    }
    tileStride = (ScreenWidth + TILE_SIZE - 1) / TILE_SIZE;

    tileFlags.resize(tiles.size());
}
// Capture the current image on the screen
void frameThread::CaptureScreen(){
    HDC hdcScreen = GetDC(NULL); 
    HDC hdcMemDC = CreateCompatibleDC(hdcScreen); 

    HBITMAP hBitmap = CreateCompatibleBitmap(hdcScreen, ScreenWidth, ScreenHeight);

    SelectObject(hdcMemDC, hBitmap);

    BitBlt(
        hdcMemDC,
        0, 0, 
        ScreenWidth, ScreenHeight,
        hdcScreen,
        0, 0,       
        SRCCOPY 
    );

    // Describe the bitmap format we want
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = ScreenWidth;
    bmi.bmiHeader.biHeight = -ScreenHeight; // negative = top-down image
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    GetDIBits(
        hdcMemDC,
        hBitmap,
        0,
        ScreenHeight,
        pixels.data(),
        &bmi,
        DIB_RGB_COLORS
    );

    DeleteObject(hBitmap);
    DeleteDC(hdcMemDC); 
    ReleaseDC(NULL, hdcScreen); 

    frame.pixels = pixels;
}

// Can optimize to save the data directly into the buffers when called. Need to work around 
// The partial frame and its data positioning.
std::vector<uint8_t> frameThread::encodeWebP(int width, int height, std::vector<uint8_t> pixelData){

    WebPConfig config;
    WebPPicture picture;
    WebPMemoryWriter writer;

    WebPConfigPreset(&config, WEBP_PRESET_DEFAULT,25);
    config.lossless = 0;
    config.method = 4;
    config.thread_level = 1;

    WebPPictureInit(&picture);
    picture.width = width;
    picture.height = height;

    WebPPictureImportBGRA(
        &picture,
        pixelData.data(),
        width * 4
    );

    WebPMemoryWriterInit(&writer);
    picture.writer = WebPMemoryWrite;
    picture.custom_ptr = &writer;

    WebPEncode(&config,&picture);

    uint8_t* output = writer.mem;
    size_t outputSize = writer.size;

    std::vector<uint8_t> data(output,output + outputSize);
    WebPMemoryWriterClear(&writer);
    WebPPictureFree(&picture);

    return data;
}

// Take a whole frame, convert to uint8_t and store in the buffer
void frameThread::serializeFullFrame(const Frame& frame, uint8_t frameID){
    buffer.clear();
    bufferData.clear();

    uint32_t w = boost::endian::native_to_big((uint32_t)frame.width);
    uint32_t h = boost::endian::native_to_big((uint32_t)frame.height);
    std::vector<uint8_t> pixelData = encodeWebP(frame.width,frame.height,frame.pixels);
    uint32_t size = boost::endian::native_to_big((uint32_t)pixelData.size());

    auto append = [](std::vector<uint8_t>& currBuffer, auto& value){
        uint8_t* p = reinterpret_cast<uint8_t*>(&value);
        currBuffer.insert(currBuffer.end(),p,p + sizeof(value));
    };

    bufferData.insert(bufferData.end(),frameID);
    append(bufferData,w);
    append(bufferData,h);
    append(bufferData,size);
//Copy the pixel data.
    bufferData.insert(bufferData.end(),
                  pixelData.begin(),
                  pixelData.end());

    PacketHeader header;
    header.length = boost::endian::native_to_big((uint32_t)bufferData.size()-1);
    header.id = static_cast<headerID>(boost::endian::native_to_big((uint32_t)headerID::fullCapture));
    append(buffer,header.id);
    append(buffer,header.length);    


    buffer.insert(buffer.end(),bufferData.begin(),bufferData.end());

}

// Take a vector of tiles, convert it into uint8_t format and store it in the buffer. 
void frameThread::serializeTile(const std::vector<TileUpdate>& changed, uint8_t frameID){

    buffer.clear();
    bufferData.clear();

    auto append = [](std::vector<uint8_t>& currBuffer, auto& value){
        uint8_t* p = reinterpret_cast<uint8_t*>(&value);
        currBuffer.insert(currBuffer.end(),p,p + sizeof(value));
    };

// For each Tile update, need the pixel data, the x,y, width, height and size of pixeldata.
    for(const TileUpdate& tile: changed){
        // Add in the header first.
        std::vector<uint8_t> pixelData = encodeWebP(tile.tile.width,tile.tile.height,tile.pixels);
        uint32_t dataSize = pixelData.size();
        dataSize = boost::endian::native_to_big(dataSize);
        append(bufferData, dataSize);

        // Add in the x data.
        uint32_t x = boost::endian::native_to_big(tile.tile.x);
        append(bufferData,x);

        // Add in the y data.
        uint32_t y = boost::endian::native_to_big(tile.tile.y);
        append(bufferData,y);

        // Add in the width data.
        uint32_t width = boost::endian::native_to_big(tile.tile.width);
        append(bufferData, width);

        // Add in the height data.
        uint32_t height = boost::endian::native_to_big(tile.tile.height);
        append(bufferData, height);

        // Add in the pixel data.
        auto oldSize = bufferData.size();
        bufferData.resize(oldSize + pixelData.size());
        std::memcpy(bufferData.data() + oldSize, pixelData.data(),pixelData.size());
    }

    PacketHeader header;
    uint32_t payloadSize = sizeof(uint32_t) + bufferData.size(); // add in the uint32_t to include the tile count that is added later.
    header.length = boost::endian::native_to_big(payloadSize);
    header.id = static_cast<headerID>(boost::endian::native_to_big((uint32_t)headerID::capture));
    append(buffer,header.id);
    append(buffer,header.length);

    //append the frameID.
    buffer.insert(buffer.end(),frameID);

    uint32_t tileCount = boost::endian::native_to_big(static_cast<uint32_t>(changed.size()));
    append(buffer,tileCount);

    buffer.insert(buffer.end(),bufferData.begin(),bufferData.end());
}

//Iterate through each pixel to see if there is a change. If there are no changes, return False, else return True.
bool frameThread::TileChange(const Tile& tile, const std::vector<uint8_t>& oldPixels,
     const std::vector<uint8_t>& newPixels, int screenWidth){
        for (int i = 0; i< tile.height; i++){
            int currIndex = (tile.x + ((tile.y + i) * screenWidth)) * 4;
            for(int j = 0; j < (tile.width * 4); j++){
                if(oldPixels[currIndex] != newPixels[currIndex]){
                    return true;
                }                
                currIndex += 1;
            }
        }
        return false;
}

//Takes a start point and merges adjacent tiles to make a larger rectangle with 75% of tiles being True.
rectangleData frameThread::RectangleCalc(std::vector<bool>& TileFlags, int start, int stride){
    int TileCount = TileFlags.size();
    int originX = start % stride; // remainder = x position
    int originY = start / stride; // whole division Truncates.

    int remainingX = stride - originX - 1;
    int remainingY = (TileCount/stride) - originY - 1;


    int xDepth = 0; // how far right from origin
    int yDepth = remainingY; // how far left from origin.

    //stage 1 move right as far as possible 
    while(xDepth < remainingX && TileFlags[start + xDepth + 1]){
        ++xDepth;
    }

    for(int i = 0; i <= xDepth; i++){
        int pos = start + i;
        int counter = 0;
        while(counter < remainingY && TileFlags[pos + stride]){
            pos += stride;
            ++counter;
        }
        yDepth = (std::min)(yDepth,counter);
    }


    double validPercent = 1;
    int invalid = 0;
    while(validPercent >= 0.75){
        int total = (xDepth + 1) * (yDepth + 1);
        double xPercent = 0;
        double yPercent = 0;
        
        int xCount = 0;
        int yCount = 0;

        // current position = start + stride*y + xDepth + 1
        int curr = start + xDepth + 1;
        if(xDepth < remainingX){
            for(size_t y = 0; y <= yDepth; y++){
                if(!TileFlags[curr]){
                    ++xCount;
                }
                curr += stride;
            }
            xPercent = 1 - (static_cast<double>(xCount + invalid)/(total + yDepth + 1));
        }
        //current position = start + stride * yDepth + 1
        curr = start + (yDepth + 1) * stride;
        if(yDepth < remainingY){
            for(size_t x = 0; x <= xDepth; x++){
                if(!TileFlags[curr]){
                    ++yCount;
                }
                ++curr;
            }
            yPercent = 1 - (static_cast<double>(yCount + invalid)/(total + xDepth + 1));
        }
        if (xPercent >= yPercent && xPercent >= 0.75){
            validPercent = xPercent;
            invalid += xCount;
            ++xDepth;
        }

        else if (xPercent < yPercent && yPercent >= 0.75){
            validPercent = yPercent;
            invalid += yCount;
            ++yDepth;
        }
        else{
            validPercent = 0;
        }
    }

    int pos = start;
    for(size_t y = 0; y <= yDepth; y++){
        for (size_t x = 0; x <= xDepth; x++){
            TileFlags[pos + x] = false;
        }
        pos += stride;
    }

    // rectangleData stores start pos and width/height not steps from spawn.
    return{start, originX, originY, xDepth + 1, yDepth + 1};
}

//Takes the map of tileFlags and creates a vector of merged tiles
std::vector<rectangleData> frameThread::MergeTiles(std::vector<bool>& TileFlags, int tileStride){
    std::vector<rectangleData> changed;
    for(size_t pos = 0; pos < TileFlags.size(); pos++){
        if (TileFlags[pos] == true){
            changed.push_back(RectangleCalc(TileFlags, pos,tileStride));
        }
    }
    return changed;
}

// Call this function at the start of the thread to begin the main loop.
void frameThread::run(){
    CaptureScreen();
    serializeFullFrame(frame,frameID);
    auto fullCapture = std::make_shared<const std::vector<uint8_t>>(buffer);
    std::atomic_store(&latestFullFrame, fullCapture);
    mainLoop();
}

// Main loop for the thread. Captures the screen, checks for changed tiles and merges 
// them together where useful and then either saves to the full or partial frame shared pointer.
void frameThread::mainLoop(){
    while(!endLoop.load()){
        CaptureScreen();

        for(std::size_t i = 0; i < tiles.size(); ++i){
            tileFlags[i] = TileChange(tiles[i], oldPixels,frame.pixels,ScreenWidth);
        }

        std::vector<rectangleData> MergedTiles = MergeTiles(tileFlags, tileStride);
        std::vector<TileUpdate> changed;
        size_t partialSize = 0;
        for(const rectangleData& tileData: MergedTiles){
            int lastTileX = tileData.origin + tileData.xDepth - 1;
            int lastTileY = tileData.origin + (tileData.yDepth- 1) * tileStride;

            Tile tile;
            TileUpdate update;

            tile.x = tileData.startX * TILE_SIZE;
            tile.y = tileData.startY * TILE_SIZE;

            tile.width = (tileData.xDepth -1) * TILE_SIZE + tiles[lastTileX].width;
            tile.height = (tileData.yDepth -1)* TILE_SIZE + tiles[lastTileY].height;

            partialSize += tile.width * tile.height * 4;

            update.tile = tile;
            update.pixels.resize(tile.width * tile.height * 4);
            for(int row = 0; row < tile.height; row++){
                int source = (tile.x + ((tile.y + row) * ScreenWidth)) * 4;
                int dest = row * tile.width *4;
                std::memcpy(update.pixels.data() + dest, frame.pixels.data() + source, tile.width * 4);
            }
            changed.push_back(std::move(update));
        }

        if (partialSize > frame.pixels.size()/2 || partialFrames >=30){
            ++frameID;
            serializeFullFrame(frame,frameID);
            auto Fullcapture = std::make_shared<const std::vector<uint8_t>>(buffer);
            std::atomic_store(&latestFullFrame, Fullcapture);
            std::memcpy(oldPixels.data(), frame.pixels.data(), frame.pixels.size());
            partialFrames = 0;
        }
        else{
            serializeTile(changed, frameID);
            auto capture = std::make_shared<const std::vector<uint8_t>>(buffer);
            std::atomic_store(&latestFrame, capture);
            partialFrames += 1;
        }
    }
    
}