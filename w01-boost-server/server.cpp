/*
    This server is a small HTTP server built with Boost.Asio
    and Boost.Beast. It listens on port 8080 and handles multiple
    clients at the same time using threads.
    When a client sends a POST request to /task,
    the server stores the task in memory. When a client sends
    a GET request to /tasks, it returns all stored tasks.
    Access to the shared task list is protected with a mutex,
    so multiple clients can safely add or retrieve tasks
    concurrently. Everything runs in RAM — no database is used
    — making it a lightweight, in-memory task server.

    - To compile
        g++ server.cpp -std=c++17 -I/opt/homebrew/include -lpthread -o server ./server
        
    - To run
        ./server

    - Add Task (POST)
        curl -X POST localhost:8080/task -d "Task message"
    - Retrieve Tasks (GET)
        curl localhost:8080/tasks
*/


// Boost.Beast -> HTTP functionality (parsing requests/responses)
// Boost.Asio -> low-level networking (sockets, TCP/IP)
// mutex -> allows safe concurrent access to shares data
// vector<string> -> simple in-memory storage for tasks

// -I is used in the compiling command to include path:
// otherwise, compiler doesn't know where Boost headers are
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/asio.hpp>
#include <iostream>
// -lpthread -> link with the POSIX threads library
// server uses multiple threads (std::thread) for concurrency
#include <thread>
#include <vector>
#include <mutex>

namespace beast = boost::beast;
namespace http = beast::http;
namespace asio = boost::asio;
using tcp = asio::ip::tcp; // type alias for TCP socket
// TCP socket == interface for stream communication over IP networks

// in-memory "database" of tasks
std::vector<std::string> tasks; // stores tasks in RAM

// prevents race conditions when multiple threads modify "tasks"
std::mutex tasks_mutex; // ensures thread-safe access

void handle_session(tcp::socket socket) {
    try {
        // temporary storage for incoming data
        beast::flat_buffer buffer;
        // represents incoming HTTP request
        http::request<http::string_body> req;

        // read HTTP request from the client
        http::read(socket, buffer, req);

        // object for response
        http::response<http::string_body> res;
        // match HTTP version
        res.version(req.version());
        // HTTP header
        res.set(http::field::server, "BoostServer");

        if (req.method() == http::verb::post && req.target() == "/task") {
            // lock for thread safety
            std::lock_guard<std::mutex> lock(tasks_mutex);
            // store the task
            tasks.push_back(req.body());

            // 200 OK
            res.result(http::status::ok);
            // response body
            res.body() = "Task stored\n";
        }

        else if (req.method() == http::verb::get && req.target() == "/tasks") {
            // lock for thread safety
            std::lock_guard<std::mutex> lock(tasks_mutex);

            std::string body;
            for (auto& t : tasks)
                // combine all tasks into response
                body += t + "\n";

            res.result(http::status::ok);
            res.body() = body;
        }

        else {
            // if the path or method isn't recognized -> 404
            res.result(http::status::not_found);
            res.body() = "Route not found\n";
        }

        // set Content_Length automatically
        res.prepare_payload();
        // send the HTTP response over TCP
        http::write(socket, res);
    }
    catch (...) {}
}

int main() {
    // Boost.Adio I/O context
    asio::io_context ioc{1};
    // listen on TCP port 8080
    tcp::acceptor acceptor(ioc, {tcp::v4(), 8080});

    std::cout << "Server running on port 8080\n";

    while (true) {
        // new socket for each client
        tcp::socket socket(ioc);
        // wait for client to connect
        acceptor.accept(socket);

        // multiple clients can connect simultaneously
        // handle client in new thread
        std::thread{handle_session, std::move(socket)}.detach();
    }
}
