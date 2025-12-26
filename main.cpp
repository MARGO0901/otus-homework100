
#include <boost/asio.hpp>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>

#include "lib/async.h"

namespace {
    std::atomic<int> count_session{0};
}

using boost::asio::ip::tcp;
class Session : public std::enable_shared_from_this<Session>{
public:
    Session(tcp::socket socket, int size, std::shared_ptr<async::handle_t> handle_ptr)
        : socket_(std::move(socket))
        , bulk_size_(size)
        , handle_ptr_(handle_ptr) {}
    void start() {
        //std::cout << "start session" << std::endl;
        ++count_session;
        do_read();
    }
    ~Session() {
        --count_session;
        if (count_session == 0) {
            async::printLastSimbols(*handle_ptr_);
        }
    }
private:
    void do_read() {
        //создание shared_ptr на самого себя
        auto self(shared_from_this());
        //вычитывание пришедших байт у сокета (задание для io_context)
        socket_.async_read_some(boost::asio::buffer(data_, max_length), 
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (ec == boost::asio::error::eof) {
                    // Клиент корректно закрыл соединение
                    //std::cout << "Client disconnected (EOF)" << std::endl;
                    return; 
                }
                if (ec) {
                    std::cerr << "Read error: " << ec.message() << std::endl;
                    return;
                }
                if (length > 0) {
                    std::string receive(data_, length);

                    //разбить на строки
                    std::istringstream stream(receive);
                    std::string line;
                    int line_count = 0;

                    while(std::getline(stream, line)) {
                        async::receive(*handle_ptr_, line.c_str(), line.size());
                    }
                    do_write(length);
                } else {
                    do_read();
                }
                
            });   
    }

    //для ответа клиенту
    void do_write(std::size_t length) {
        auto self(shared_from_this());
        boost::asio::async_write(socket_, boost::asio::buffer(data_, length),
            [this, self](boost::system::error_code ec, std::size_t) {
                if (!ec) {
                    do_read();
                }
            });
    }

    tcp::socket socket_;
    enum { max_length = 1024 };
    char data_[max_length];
    int bulk_size_;
    std::shared_ptr<async::handle_t> handle_ptr_;
};


class Server {
public:
    Server(boost::asio::io_context &io_context, short port, int size) : 
        acceptor_(io_context, tcp::endpoint(tcp::v4(), port))
        , bulk_size_(size) {
        handle_ptr_ = std::make_shared<async::handle_t>(async::connect(bulk_size_));
        do_accept();
    }
private:
    void do_accept() {
        //как только установится соединение, вызвать этот обработчик
        acceptor_.async_accept([this](boost::system::error_code ec, tcp::socket socket) {
            if(!ec) {
                //продление жизни объекта при выходе из области видимости
                std::make_shared<Session>(std::move(socket), bulk_size_, handle_ptr_)->start();
            }

            do_accept();
        });
        
    }

    //слушает и принимает входящее соединение
    tcp::acceptor acceptor_;
    int bulk_size_;
    std::shared_ptr<async::handle_t> handle_ptr_;
};


int main(int argc, char* argv[]) {
    try {
        if(argc != 3) {
            std::cerr << "Usage: async_tcp_echo_server <port>\n";
            return 1;
        }
        boost::asio::io_context io_context;

        Server server(io_context, std::atoi(argv[1]), std::atoi(argv[2]));
        io_context.run();
    } catch(const std::exception& ex) {
        std::cerr << "Exception: " << ex.what() << "\n";
    }
    return 0;
}