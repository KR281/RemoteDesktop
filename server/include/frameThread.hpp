#pragma once

#include <atomic>
#include <memory>
#include <vector>

#include "Frame.h"
#include "rectangleData.hpp"
#include "Tile.h"
#include "TileUpdate.h"

class frameThread {
    public:
        frameThread(std::shared_ptr<const std::vector<uint8_t>>& latestFrameVal,
             std::shared_ptr<const std::vector<uint8_t>>& latestFullFrameVal,
             std::atomic<bool>& endLoopVal);
        void setupTiles();
        void setupData();
        void run();

    private:
        std::shared_ptr<const std::vector<uint8_t>>& latestFrame;
        std::shared_ptr<const std::vector<uint8_t>>& latestFullFrame;

        std::atomic<bool>& endLoop;

        uint8_t frameID;
        Frame frame;
        int partialFrames;

        std::vector<uint8_t> buffer;
        std::vector<uint8_t> bufferData; 


        std::vector<Tile> tiles;
        std::vector<bool> tileFlags;
        int ScreenWidth; 
        int ScreenHeight; 
        int tileStride;

        std::vector<uint8_t> oldPixels;
        std::vector<uint8_t> pixels;

        void CaptureScreen();
        std::vector<uint8_t> encodeWebP(int width, int height, std::vector<uint8_t> pixelData);
        void serializeFullFrame(const Frame& frame, uint8_t frameID);
        void serializeTile(const std::vector<TileUpdate>& changed, uint8_t frameID);
        bool TileChange(const Tile& tile, const std::vector<uint8_t>& oldPixels,
                const std::vector<uint8_t>& newPixels, int screenWidth);
        rectangleData RectangleCalc(std::vector<bool>& TileFlags, int start, int stride);
        std::vector<rectangleData> MergeTiles(std::vector<bool>& TileFlags, int tileStride);
        void mainLoop();

};