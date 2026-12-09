#include "Client.hpp"
#include "Frame.h"
#include "Input.h"
#include "NetworkConfig.h"
#include "PacketHeader.h"

#include <boost/asio.hpp>
#include <boost/endian/conversion.hpp>
#include <openssl/ssl.h>
#include <openssl/crypto.h>

#include <atomic>
#include <cstring>
#include <iostream>
#include <memory>
#include <queue>
#include <string>
#include <vector>



using boost::asio::ip::tcp;

Client::Client(std::atomic<bool>& runningVal, 
        std::shared_ptr<ReceivedPacket>& latestDataVal,
        std::shared_ptr<ReceivedPacket>& fullFrameDataVal,
        std::queue<InputEvent>& KeyInputsVal, 
        InputEvent& posVal,
        std::mutex& KeyInputsMutexVal)
    : io(),
        socket(io),
        resolver(io),
        latestData(latestDataVal),
        fullFrameData(fullFrameDataVal),
        KeyInputs(KeyInputsVal),
        KeyInputsMutex(KeyInputsMutexVal),
        timer(io),
        pos(posVal),
        strand(boost::asio::make_strand(io)),
        running(runningVal)
{

}
//Call at start to begin the network connection. Public method
void Client::run(){
    endpoints = resolver.resolve(Config::SERVERADDRESS, std::to_string(Config::SERVER_PORT));
    startConn();
    io.run();
}

// Attempts to connect to socket.
void Client::startConn(){
    boost::asio::async_connect(socket,endpoints,
        [this](boost::system::error_code ec, auto){
            if(!ec){
                connected = true;
                resetPending = false;
                startRead(); // reading screenshots from server
                startStream(); // sending over user inputs
            }
            else{
                handle_error(ec);
            }
        });
}
/*
decltype(e) asks what type "e" is.
decay_t cleans it up. If it is a reference (&), it will return the type directly:
int& -> int.
Also removes qualifiers like const.
std::decay_t<decltype(e)> gives the pure type of e.

using T sets the T to be the type requested (std::decay_t<decltype(e)>)
*/

// Serialize the key inputs and mouse data Will probably move to separate thread later on
std::vector<uint8_t> Client::serialize(const InputEvent& event){
    res.clear();
    eventData.clear();


    auto append = [&](auto value){
        std::array<std::uint8_t, sizeof(value)> bytes;
        std::memcpy(bytes.data(), &value, sizeof(value));
        eventData.insert(eventData.end(), bytes.begin(), bytes.end());
    };

    eventData.push_back(static_cast<uint8_t>(event.type));

    std::visit([&](auto&& e){
        using T = std::decay_t<decltype(e)>;
        
        if constexpr (std::is_same_v<T, KeyEvent>) {
            int32_t keycode = boost::endian::native_to_big(e.keycode);
            append(keycode);
            eventData.push_back(static_cast<uint8_t>(e.down)); 
        }

        else if constexpr (std::is_same_v<T, MouseBtnEvent>) {
            eventData.push_back((e.button));
            eventData.push_back((e.clicks));
            eventData.push_back(static_cast<uint8_t>(e.down));
            uint32_t x;
            std::memcpy(&x, &e.x,sizeof(x));
            append(boost::endian::native_to_big(x));

            uint32_t y;
            std::memcpy(&y, &e.y,sizeof(y));
            append(boost::endian::native_to_big(y));
        }

        else if constexpr (std::is_same_v<T, MouseWheelEvent>) {
            uint32_t y;
            std::memcpy(&y, &e.scroll_y,sizeof(y));
            append(boost::endian::native_to_big(y));
        }

        else if constexpr (std::is_same_v<T, MouseMovement>) {
            uint32_t x;
            std::memcpy(&x, &e.mouse_x,sizeof(x));
            append(boost::endian::native_to_big(x));

            uint32_t y;
            std::memcpy(&y, &e.mouse_y,sizeof(y));
            append(boost::endian::native_to_big(y));
        }

    },event.data);

    PacketHeader header;
    header.id = static_cast<headerID>(boost::endian::native_to_big((uint32_t)headerID::userInput));
    header.length = boost::endian::native_to_big((uint32_t)eventData.size());
    res.resize(sizeof(header));
    std::memcpy(res.data(),&header,sizeof(header));

    res.insert(res.end(),eventData.begin(),eventData.end());

    return res;
}

// startStream begins the chain for sending data over.
void Client::startStream(){
    if (!running.load() || !connected) return;
    timer.expires_after(std::chrono::milliseconds(16));
    timer.async_wait(
        boost::asio::bind_executor(
            strand,
            [this](auto ec)
            {
                if(ec == boost::asio::error::operation_aborted){
                    return;
                }
                if(ec){
                    handle_error(ec);
                    return;
                }
                sendSnapshot();
                sendMouse();
                startStream();
    }));
}
// function to add the mouse data to the queue
void Client::sendMouse(){
    InputEvent mm;
    {
        std::lock_guard<std::mutex> lock(KeyInputsMutex);
        mm = pos;
    }
    
    boost::asio::post(
        strand,
        [this, mm]() 
        {
            sendQueue.push_back(serialize(mm));
            sendData();
        });
}

// function to add the keypress data to the queue
void Client::sendSnapshot(){ 
    {
        std::lock_guard<std::mutex> lock(KeyInputsMutex);
        KeyInputs.swap(snapshot);
    }

    boost::asio::post(
        strand,
        [this, snapshot = std::move(snapshot)]() mutable
        {
            while(!snapshot.empty()){
                auto& event = snapshot.front();
                sendQueue.push_back(serialize(event));
                snapshot.pop();
            }
            sendData();
        });
}

// function to send data stored within the queue.
void Client::sendData(){
    if(writing || sendQueue.empty()) return;

    writing = true;
    std::vector<uint8_t>& data = sendQueue.front();


    boost::asio::async_write(socket,
        boost::asio::buffer(data),
        boost::asio::bind_executor(
            strand,
            [this](const boost::system::error_code& ec, std::size_t)
            {
                writing = false;
                if(ec){
                    handle_error(ec);
                    return;
                }

                sendQueue.pop_front();
                sendData();            
    }));
}

// Beginning of the read function 
// Gets the packetHeader. 4 bytes for header.ID, 4 for length and 1 for frameID.
void Client::startRead() {
    if (!running.load() || !connected) return;
    boost::asio::async_read(
        socket,
        boost::asio::buffer(&header.id, 4),
        [this](boost::system::error_code ec, std::size_t){
            if (ec){
                handle_error(ec);
                return;
            }

            boost::asio::async_read(
                socket,
                boost::asio::buffer(&header.length, 4),
                [this](boost::system::error_code ec, std::size_t) {
                    if (ec){
                        handle_error(ec);
                        return;
                    }
                    header.id = static_cast<headerID>(
                        boost::endian::big_to_native((uint32_t)header.id));
                    header.length = boost::endian::big_to_native(header.length);
                    if (header.id == headerID::error){
                        readError();
                        return;
                    }
                    boost::asio::async_read(
                        socket,
                        boost::asio::buffer(&frameID,1),
                        [this](boost::system::error_code ec, std::size_t) {
                            if (ec){
                                handle_error(ec);
                                return;
                            }
                        readData();
                    });
                    
            });
    });
}

// If the message is type error, deal with the error here. Not for network errors.
void Client::readError(){
    std::shared_ptr<std::string> message = std::make_shared<std::string>(header.length,'\0');
    boost::asio::async_read(socket,
        boost::asio::buffer(*message),
        [this, message](boost::system::error_code ec, std::size_t size){
            if (ec){
                handle_error(ec);
                return;
            }
            reset();
        });
}

// Data is read here
void Client::readData() {
    buffer.resize(header.length);

    boost::asio::async_read(socket,
        boost::asio::buffer(buffer.data(), buffer.size()),
        [this](boost::system::error_code ec, std::size_t size) {
            if (ec){
                handle_error(ec);
                return;
            }
            handlePacket();
            startRead();
        });
}

// Data is moved to the main loop here via shared pointers. 
void Client::handlePacket() {
    auto package = std::make_shared<ReceivedPacket>();
    package->id = header.id;
    package->frameID = frameID;
    package->data = buffer;
    if(header.id == headerID::fullCapture){
        std::atomic_store(&fullFrameData,package);
    }
    else{
        std::atomic_store(&latestData,package);
    }
    
}

// Decides whether to shutdown or reset the network.
void Client::handle_error(const boost::system::error_code& ec){

    if (!running.load() || ec == boost::asio::error::operation_aborted || resetPending == true){
        return;
    }

    if(ec == boost::asio::error::connection_reset ||
       ec == boost::asio::error::broken_pipe ||
       ec == boost::asio::error::network_unreachable ||
       ec == boost::asio::error::host_unreachable ||
       ec == boost::asio::error::not_connected ||
       ec == boost::asio::error::timed_out ||
       ec == boost::asio::error::try_again ||
       ec == boost::asio::error::eof){
    reset();
    }
    else{
        shutdown();
    }

}
//Reset the network
void Client::reset(){
    boost::asio::post(io, [this](){
        if (connected == false) return;
        connected = false;
        resetPending = true;
        boost::system::error_code ec;
        
        
        timer.cancel();
        socket.close(ec);

        if (running.load()){
            socket = tcp::socket(io); //need to give an new socket or reopen the old one. 
            startConn();
        }
    });
}

// Shut down the network
void Client::shutdown(){
    running.store(false);
    boost::asio::post(io, [this](){

        boost::system::error_code ec;

        timer.cancel();
        socket.close(ec);
    });
}