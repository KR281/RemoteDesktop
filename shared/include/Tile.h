#pragma once
#pragma pack(push, 1)
struct Tile //16 bytes total.
{
    uint32_t x; 
    uint32_t y;
    uint32_t width;
    uint32_t height;
};
#pragma pack(pop)   
