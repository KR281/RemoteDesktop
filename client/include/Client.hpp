#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <queue>
#include <vector>

#include <boost/asio.hpp>
#include <boost/asio/ssl.hpp>


#include "Input.h"
#include "Frame.h"
#include "ReceivedPacket.h"




using boost::asio::ip::tcp;
class Client {
    public:
        Client(std::atomic<bool>& runningVal, 
            std::shared_ptr<ReceivedPacket>& latestDataVal,
             std::shared_ptr<ReceivedPacket>& fullFrameDataVal,
              std::queue<InputEvent>& KeyInputsVal,
              InputEvent& posVal, 
              std::mutex& KeyInputsMutexVal);
              
        void run();
        void shutdown();
    private:
        boost::asio::io_context io;
        tcp::socket socket;
        std::queue<InputEvent> snapshot;

        tcp::resolver resolver;
        tcp::resolver::results_type endpoints;

        PacketHeader header;
        
        InputEvent& pos;
        std::vector<uint8_t> buffer;
        std::queue<InputEvent>& KeyInputs;
        std::mutex& KeyInputsMutex;
        boost::asio::steady_timer timer;
        std::deque<std::vector<uint8_t>> sendQueue;
        bool writing = false;

        boost::asio::strand<boost::asio::io_context::executor_type> strand;

        std::shared_ptr<ReceivedPacket>& latestData;
        std::shared_ptr<ReceivedPacket>& fullFrameData;

        uint8_t frameID;

        std::vector<uint8_t> res;
        std::vector<uint8_t> eventData;

        std::vector<uint8_t> serialize(const InputEvent& event);

        bool connected = false;
        bool resetPending = false;
        std::atomic<bool>& running;

        void startConn();
        void startRead();
        void sendData();
        void startStream();
        void sendSnapshot();
        void sendMouse();
        void readError();
        void readData();
        void handlePacket();
        void handle_error(const boost::system::error_code& ec);
        void reset();
        
};