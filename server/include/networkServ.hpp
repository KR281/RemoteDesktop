#pragma once

#include <atomic>
#include <memory>
#include <queue>
#include <vector>

#include <boost/asio.hpp>

#include "Frame.h"
#include "Input.h"
#include "PacketHeader.h"


using boost::asio::ip::tcp;
class networkServ {
    public:
        networkServ(std::atomic<bool>& runningVal, 
            std::shared_ptr<const std::vector<uint8_t>>& latestFrameVal,
            std::shared_ptr<const std::vector<uint8_t>>& latestFullFrameVal,
            std::shared_ptr<const InputEvent>& latestMouseVal,
            std::queue<InputEvent>& KeyInputsVal,
            std::mutex& KeyInputsMutexVal);
        void run();
        void shutdown();
    private:
        boost::asio::io_context io;
        tcp::acceptor acceptor;
        
        tcp::socket socket;
        std::atomic<bool>& running;
        std::shared_ptr<const std::vector<uint8_t>>& latestFrame;
        std::shared_ptr<const std::vector<uint8_t>>& latestFullFrame;
        std::shared_ptr<const InputEvent>& latestMouse;
        boost::asio::steady_timer timer;
        PacketHeader header;
        std::vector<uint8_t> buffer;

        std::queue<InputEvent>& KeyInputs;
        std::mutex& KeyInputsMutex;

        bool connected = false;
        bool resetPending = false;


        InputEvent ServerDeserialize();
        void acceptConn();
        void startStream();
        void sendFullFrame();
        void startRead();
        void readData();
        void sendFrame();
        void handle_error(const boost::system::error_code& ec);
        void reset();
        
};