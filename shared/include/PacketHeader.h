#pragma once
#include <cstdint>

enum class headerID: uint32_t{
    capture,
    fullCapture,
    error,
    userInput,
    screenData
};

#pragma pack(push, 1)
struct PacketHeader{
    headerID id;
    uint32_t length;
};
#pragma pack(pop)

