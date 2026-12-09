#include <atomic>
#include <iostream>
#include <queue>
#include <windows.h>
#include <wrl/client.h>


#include <boost/asio.hpp>
#include <boost/endian/conversion.hpp>
#include <openssl/crypto.h>
#include <openssl/err.h>
#include <openssl/ssl.h>


#include "Frame.h"
#include "Input.h"
#include "networkServ.hpp"
#include "NetworkConfig.h"
#include "PacketHeader.h"
#include "ScreenData.h"

using boost::asio::ip::tcp;

networkServ::networkServ(std::atomic<bool>& runningVal, 
    std::shared_ptr<const std::vector<uint8_t>>& latestFrameVal, 
    std::shared_ptr<const std::vector<uint8_t>>& latestFullFrameVal,
    std::shared_ptr<const InputEvent>& latestMouseVal,
    std::queue<InputEvent>& KeyInputsVal,
    std::mutex& KeyInputsMutexVal)
    :io(),
    acceptor(io,tcp::endpoint(tcp::v4(),Config::SERVER_PORT)), 
    socket(io),
    running(runningVal),
    latestFrame(latestFrameVal),
    latestFullFrame(latestFullFrameVal),
    timer(io),
    KeyInputs(KeyInputsVal),
    KeyInputsMutex(KeyInputsMutexVal),
    latestMouse(latestMouseVal)
    {
    }

// called to start the server. Can be accessed outside the class
void networkServ::run(){
    acceptConn();
    io.run();
}

// Deserialize data from the network. This data will be user inputs. Determines which type of input
// stores it inside InputEvent object. 
InputEvent networkServ::ServerDeserialize(){
    size_t offset = 0;
    std::string id;

    InputEvent res;
    res.type = EventID::error;
    
    if(buffer.empty()){
        return res;
    }

    EventID currType;
    std::memcpy(&currType,buffer.data()+ offset, 1); //load event type here

    offset += 1;
    // Next is getting the eventData. Must create the variant first.
    // Use the res.type to select the approrpiate version.
    if(EventID::keyboard == currType){ //size = 5.
        if(buffer.size() == 1 + sizeof(KeyEvent)){
            KeyEvent event;
            std::memcpy(&event,buffer.data()+offset,header.length-1);
            event.keycode = boost::endian::big_to_native(event.keycode);
            res.data = event;
            res.type = currType;
        }
    }

    else if(EventID::mouseBtn == currType){
        if(buffer.size() == 1 + sizeof(MouseBtnEvent)){
            MouseBtnEvent event;
            std::memcpy(&event,buffer.data()+offset,header.length-1);

            uint32_t temp;
            std::memcpy(&temp, &event.x,sizeof(temp));
            temp = boost::endian::big_to_native(temp);
            std::memcpy(&event.x,&temp,sizeof(temp));

            std::memcpy(&temp, &event.y,sizeof(temp));
            temp = boost::endian::big_to_native(temp);
            std::memcpy(&event.y,&temp,sizeof(temp));

            res.data = event;
            res.type = currType;
        }
    }

    else if(EventID::mouseWheel == currType){
        if(buffer.size() == 1 + sizeof(MouseWheelEvent)){
            MouseWheelEvent event;
            std::memcpy(&event,buffer.data()+offset,header.length-1);
            uint32_t temp;
            std::memcpy(&temp, &event.scroll_y,sizeof(temp));
            temp = boost::endian::big_to_native(temp);
            std::memcpy(&event.scroll_y,&temp,sizeof(temp));

            res.data = event;
            res.type = currType;
        }
    }

    else if(EventID::mouseMove == currType){
        if(buffer.size() == 1 + sizeof(MouseMovement)){
            MouseMovement event;
            std::memcpy(&event,buffer.data()+offset,header.length-1);

            uint32_t temp;
            std::memcpy(&temp, &event.mouse_x,sizeof(temp));
            temp = boost::endian::big_to_native(temp);
            std::memcpy(&event.mouse_x,&temp,sizeof(temp));

            std::memcpy(&temp, &event.mouse_y,sizeof(temp));
            temp = boost::endian::big_to_native(temp);
            std::memcpy(&event.mouse_y,&temp,sizeof(temp));

            res.data = event;
            res.type = currType;
        }
    }

    else{
    }

    return res;

}

// Accepts a connection and begins the reading and sending loop
void networkServ::acceptConn(){
    acceptor.async_accept(socket,
                    [this](const boost::system::error_code& ec){
        if(!running.load()){
            return;
        }

        if(ec == boost::asio::error::operation_aborted){
            return;
        }
        if(ec){
            handle_error(ec);
            return;
        }
        connected = true;
        resetPending = false;
        startRead();
        sendFullFrame();
    });
}

// Begins the reading process. Gets the header data (ID and length) then calls readData.
void networkServ::startRead(){
    boost::asio::async_read(
        socket,
        boost::asio::buffer(&header.id,4),
        [this](boost::system::error_code ec, std::size_t bytesRead){
            if(ec){
                handle_error(ec);
                return;
            }
            header.id = static_cast<headerID>(boost::endian::big_to_native((uint32_t)header.id));
            if(header.id != headerID::userInput ){
                reset();
                return;
            };

            boost::asio::async_read(
                socket,
                boost::asio::buffer(&header.length,4),
                [this](boost::system::error_code ec, std::size_t){
                    if (ec){
                        handle_error(ec);
                        return;
                    }
                    header.length = boost::endian::big_to_native(header.length);
                    readData();
                }
            );
        }
    );
}

// Reads the main part of the data. Calls the deserialze function and pushes data to its desired location. 
// calls startRead to begin the loop again
void networkServ::readData(){
    buffer.resize(header.length); 

    boost::asio::async_read(
        socket,
        boost::asio::buffer(buffer.data(),header.length),
        [this](boost::system::error_code ec, std::size_t){
            if(ec){
                handle_error(ec);
                return;
            }

            InputEvent currEvent = ServerDeserialize();
            if(currEvent.type == EventID::mouseMove){
                std::atomic_store(&latestMouse,std::make_shared<const InputEvent>(std::move(currEvent)));
                startRead();
                return;
            }

            if(currEvent.type != EventID::error){
                {
                    std::lock_guard<std::mutex> lock(KeyInputsMutex);
                    KeyInputs.push(currEvent);
                }
            }
            if(currEvent.type == EventID::error){
                reset();
                return;
            }

            startRead();
        }
    );
}

//Beginning of main loop. Waits and sends the next frame.
void networkServ::startStream(){
    if (!running.load()){
        return;
    }
    
    timer.expires_after(std::chrono::milliseconds(16));
    timer.async_wait([this](auto ec){
        if (ec || !running.load()){
            return;
        }

        sendFrame();
    });
}

//Send over full frame of data.
void networkServ::sendFullFrame(){
    std::shared_ptr<const std::vector<uint8_t>> message = std::atomic_exchange(&latestFullFrame,std::shared_ptr<const std::vector<uint8_t>>{});
    if(!message){
        timer.expires_after(std::chrono::milliseconds(16));
        timer.async_wait([this](auto ec){
            if (ec){
                handle_error(ec);
                return;
            } 
            sendFullFrame();
        });
        return;
    }

    boost::asio::async_write(socket,
        boost::asio::buffer(*message),
        [this, message](const boost::system::error_code& ec, std::size_t){
        if (ec){
            handle_error(ec);
            return;
        }
        else{
            startStream();
        }
    });
}

//Send over the actual frame data. Loaded from main.
void networkServ::sendFrame(){
    std::shared_ptr<const std::vector<uint8_t>> message = std::atomic_exchange(&latestFullFrame,std::shared_ptr<const std::vector<uint8_t>>{});
    if(message){
        std::atomic_store(&latestFrame,std::shared_ptr<const std::vector<uint8_t>>{}); //clear the older partial frames.
    }
    else{
        message = std::atomic_exchange(&latestFrame,std::shared_ptr<const std::vector<uint8_t>>{}); //load the partial frame.
    }

    if(!message){
        startStream();
        return;
    }
    boost::asio::async_write(socket,
    boost::asio::buffer(*message),
    [this, message](const boost::system::error_code& ec, std::size_t){
        if (!ec){
            startStream(); 
        }
        else{
            handle_error(ec);
            return;
        }
    });
}

//Decide whether to reset, shutdown or ignore the error
void networkServ::handle_error(const boost::system::error_code& ec){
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

//Reset the connection
void networkServ::reset(){
    boost::asio::post(io, [this](){
        if (connected == false) return;
        connected = false;
        resetPending = true;
        boost::system::error_code ec;
        
        
        timer.cancel();
        socket.close(ec);

        if (running.load()){
            acceptConn();
        }
    });
}

// Shut down the connection 
void networkServ::shutdown(){
    running.store(false);
    boost::asio::post(io, [this](){

        boost::system::error_code ec;

        timer.cancel();
        acceptor.close(ec);
        socket.close(ec);
    });
}
