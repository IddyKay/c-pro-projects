// ============================================================================
// PROJECT 3: NETWORKED CHAT APPLICATION (Boost.Asio)
// Features: Async I/O, multithreading, room-based chat, private messages
// ============================================================================

#include <boost/asio.hpp>
#include <boost/bind/bind.hpp>
#include <iostream>
#include <set>
#include <deque>
#include <memory>
#include <string>
#include <mutex>
#include <map>

namespace asio = boost::asio;
using tcp = asio::ip::tcp;

class ChatMessage {
public:
    static constexpr size_t HEADER_LENGTH = 4;
    static constexpr size_t MAX_BODY_LENGTH = 1024;
    
    ChatMessage() : body_length_(0) {}
    
    const char* data() const { return data_; }
    char* data() { return data_; }
    
    size_t length() const { return HEADER_LENGTH + body_length_; }
    
    const char* body() const { return data_ + HEADER_LENGTH; }
    char* body() { return data_ + HEADER_LENGTH; }
    
    size_t body_length() const { return body_length_; }
    
    void body_length(size_t new_length) {
        body_length_ = new_length;
        if (body_length_ > MAX_BODY_LENGTH)
            body_length_ = MAX_BODY_LENGTH;
    }
    
    bool decode_header() {
        char header[HEADER_LENGTH + 1] = "";
        std::strncat(header, data_, HEADER_LENGTH);
        body_length_ = std::atoi(header);
        if (body_length_ > MAX_BODY_LENGTH) {
            body_length_ = 0;
            return false;
        }
        return true;
    }
    
    void encode_header() {
        char header[HEADER_LENGTH + 1] = "";
        std::sprintf(header, "%4d", static_cast<int>(body_length_));
        std::memcpy(data_, header, HEADER_LENGTH);
    }
    
private:
    char data_[HEADER_LENGTH + MAX_BODY_LENGTH];
    size_t body_length_;
};

class ChatParticipant {
public:
    virtual ~ChatParticipant() {}
    virtual void deliver(const ChatMessage& msg) = 0;
    virtual std::string get_username() const = 0;
};

using ParticipantPtr = std::shared_ptr<ChatParticipant>;

class ChatRoom {
public:
    void join(ParticipantPtr participant) {
        std::lock_guard<std::mutex> lock(mutex_);
        participants_.insert(participant);
        std::cout << participant->get_username() << " joined the room. (" 
                  << participants_.size() << " users online)\n";
    }
    
    void leave(ParticipantPtr participant) {
        std::lock_guard<std::mutex> lock(mutex_);
        participants_.erase(participant);
        std::cout << participant->get_username() << " left the room. ("
                  << participants_.size() << " users online)\n";
    }
    
    void deliver(const ChatMessage& msg, ParticipantPtr sender) {
        std::lock_guard<std::mutex> lock(mutex_);
        recent_msgs_.push_back(msg);
        while (recent_msgs_.size() > max_recent_msgs)
            recent_msgs_.pop_front();
        
        for (auto& participant : participants_) {
            if (participant != sender) { // Don't echo back to sender
                participant->deliver(msg);
            }
        }
    }
    
    void deliver_private(const ChatMessage& msg, const std::string& target_user) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto& participant : participants_) {
            if (participant->get_username() == target_user) {
                participant->deliver(msg);
                return;
            }
        }
        // User not found - could send error back to sender
    }
    
    std::vector<std::string> get_user_list() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<std::string> users;
        for (auto& p : participants_) {
            users.push_back(p->get_username());
        }
        return users;
    }
    
private:
    std::set<ParticipantPtr> participants_;
    std::deque<ChatMessage> recent_msgs_;
    static constexpr size_t max_recent_msgs = 100;
    std::mutex mutex_;
};

class ChatSession : public ChatParticipant, public std::enable_shared_from_this<ChatSession> {
public:
    ChatSession(tcp::socket socket, ChatRoom& room)
        : socket_(std::move(socket)), room_(room), username_("Unknown") {}
    
    void start() {
        room_.join(shared_from_this());
        do_read_username();
    }
    
    void deliver(const ChatMessage& msg) override {
        bool write_in_progress = !write_msgs_.empty();
        write_msgs_.push_back(msg);
        if (!write_in_progress) {
            do_write();
        }
    }
    
    std::string get_username() const override { return username_; }
    
private:
    void do_read_username() {
        auto self(shared_from_this());
        asio::async_read(socket_, asio::buffer(username_buf_, 32),
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (!ec) {
                    username_ = std::string(username_buf_);
                    username_ = username_.substr(0, username_.find('\0'));
                    std::cout << "User set username: " << username_ << "\n";
                    
                    // Send welcome message
                    ChatMessage welcome;
                    std::string msg = "Welcome, " + username_ + "! Type /help for commands.";
                    welcome.body_length(msg.length());
                    std::memcpy(welcome.body(), msg.c_str(), welcome.body_length());
                    welcome.encode_header();
                    deliver(welcome);
                    
                    do_read_header();
                } else {
                    room_.leave(shared_from_this());
                }
            });
    }
    
    void do_read_header() {
        auto self(shared_from_this());
        asio::async_read(socket_, asio::buffer(read_msg_.data(), ChatMessage::HEADER_LENGTH),
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (!ec && read_msg_.decode_header()) {
                    do_read_body();
                } else {
                    room_.leave(shared_from_this());
                }
            });
    }
    
    void do_read_body() {
        auto self(shared_from_this());
        asio::async_read(socket_, asio::buffer(read_msg_.body(), read_msg_.body_length()),
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (!ec) {
                    handle_message();
                    do_read_header();
                } else {
                    room_.leave(shared_from_this());
                }
            });
    }
    
    void handle_message() {
        std::string msg_body(read_msg_.body(), read_msg_.body_length());
        
        // Check for commands
        if (!msg_body.empty() && msg_body[0] == '/') {
            handle_command(msg_body);
        } else {
            // Regular chat message
            std::string formatted = "[" + username_ + "]: " + msg_body;
            ChatMessage msg;
            msg.body_length(formatted.length());
            std::memcpy(msg.body(), formatted.c_str(), msg.body_length());
            msg.encode_header();
            room_.deliver(msg, shared_from_this());
        }
    }
    
    void handle_command(const std::string& cmd) {
        std::istringstream iss(cmd);
        std::string command;
        iss >> command;
        
        ChatMessage response;
        std::string response_text;
        
        if (command == "/help") {
            response_text = "Commands: /help, /users, /whisper <user> <msg>, /quit";
        }
        else if (command == "/users") {
            auto users = room_.get_user_list();
            response_text = "Online users: ";
            for (const auto& u : users) response_text += u + " ";
        }
        else if (command == "/whisper") {
            std::string target;
            iss >> target;
            std::string whisper_msg;
            std::getline(iss, whisper_msg);
            if (!whisper_msg.empty() && whisper_msg[0] == ' ') 
                whisper_msg = whisper_msg.substr(1);
            
            std::string formatted = "[Whisper from " + username_ + "]: " + whisper_msg;
            ChatMessage whisper;
            whisper.body_length(formatted.length());
            std::memcpy(whisper.body(), formatted.c_str(), formatted.length());
            whisper.encode_header();
            room_.deliver_private(whisper, target);
            
            response_text = "Whisper sent to " + target;
        }
        else if (command == "/quit") {
            socket_.close();
            return;
        }
        else {
            response_text = "Unknown command: " + command;
        }
        
        response.body_length(response_text.length());
        std::memcpy(response.body(), response_text.c_str(), response.body_length());
        response.encode_header();
        deliver(response);
    }
    
    void do_write() {
        auto self(shared_from_this());
        asio::async_write(socket_, asio::buffer(write_msgs_.front().data(), write_msgs_.front().length()),
            [this, self](boost::system::error_code ec, std::size_t length) {
                if (!ec) {
                    write_msgs_.pop_front();
                    if (!write_msgs_.empty()) {
                        do_write();
                    }
                } else {
                    room_.leave(shared_from_this());
                }
            });
    }
    
    tcp::socket socket_;
    ChatRoom& room_;
    ChatMessage read_msg_;
    std::deque<ChatMessage> write_msgs_;
    std::string username_;
    char username_buf_[32] = {};
};

class ChatServer {
public:
    ChatServer(asio::io_context& io_context, const tcp::endpoint& endpoint)
        : acceptor_(io_context, endpoint) {
        do_accept();
    }
    
private:
    void do_accept() {
        acceptor_.async_accept(
            [this](boost::system::error_code ec, tcp::socket socket) {
                if (!ec) {
                    std::make_shared<ChatSession>(std::move(socket), room_)->start();
                }
                do_accept();
            });
    }
    
    tcp::acceptor acceptor_;
    ChatRoom room_;
};

// Chat Client
class ChatClient {
public:
    ChatClient(asio::io_context& io_context, const tcp::resolver::results_type& endpoints)
        : socket_(io_context), endpoints_(endpoints) {
        do_connect();
    }
    
    void write(const ChatMessage& msg) {
        asio::post(socket_.get_executor(),
            [this, msg]() {
                bool write_in_progress = !write_msgs_.empty();
                write_msgs_.push_back(msg);
                if (!write_in_progress) {
                    do_write();
                }
            });
    }
    
    void close() {
        asio::post(socket_.get_executor(), [this]() { socket_.close(); });
    }
    
private:
    void do_connect() {
        asio::async_connect(socket_, endpoints_,
            [this](boost::system::error_code ec, tcp::endpoint) {
                if (!ec) {
                    std::cout << "Connected to server!\nEnter your username: ";
                    std::string username;
                    std::getline(std::cin, username);
                    username.resize(32, '\0');
                    asio::write(socket_, asio::buffer(username, 32));
                    do_read_header();
                }
            });
    }
    
    void do_read_header() {
        asio::async_read(socket_, asio::buffer(read_msg_.data(), ChatMessage::HEADER_LENGTH),
            [this](boost::system::error_code ec, std::size_t) {
                if (!ec && read_msg_.decode_header()) {
                    do_read_body();
                } else {
                    socket_.close();
                }
            });
    }
    
    void do_read_body() {
        asio::async_read(socket_, asio::buffer(read_msg_.body(), read_msg_.body_length()),
            [this](boost::system::error_code ec, std::size_t) {
                if (!ec) {
                    std::cout.write(read_msg_.body(), read_msg_.body_length());
                    std::cout << "\n";
                    do_read_header();
                } else {
                    socket_.close();
                }
            });
    }
    
    void do_write() {
        asio::async_write(socket_, asio::buffer(write_msgs_.front().data(), write_msgs_.front().length()),
            [this](boost::system::error_code ec, std::size_t) {
                if (!ec) {
                    write_msgs_.pop_front();
                    if (!write_msgs_.empty()) {
                        do_write();
                    }
                } else {
                    socket_.close();
                }
            });
    }
    
    asio::io_context& io_context_;
    tcp::socket socket_;
    tcp::resolver::results_type endpoints_;
    ChatMessage read_msg_;
    std::deque<ChatMessage> write_msgs_;
};

