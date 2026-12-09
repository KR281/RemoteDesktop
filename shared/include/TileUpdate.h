#pragma once
#include "Tile.h"

#include <vector>
// tile, pixels
// tile holds the dimensions, pixels holds the actual pixels.
struct TileUpdate{
    Tile tile;
    std::vector<uint8_t> pixels;
};