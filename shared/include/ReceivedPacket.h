#pragma once
#include <cstdint>
#include <vector>

#include "PacketHeader.h"

struct ReceivedPacket
{
    headerID id;
    uint8_t frameID;
    std::vector<uint8_t> data;
    
};
