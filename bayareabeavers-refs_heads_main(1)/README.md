Here’s the **pure text version** of the README — no markdown formatting, just copy and paste directly into your submission form or text file:

---

CS130 Assignment 6 — BayAreaBeavers Web Server

Overview:
This project implements a modular C++ web server that adheres to the CS130 Common API. The server supports multiple request handlers and is designed so that new handlers from other teams can be added and used with zero core code modification. The implementation follows the Nginx-style block-based configuration format, uses a short-lived handler model, and provides a default 404 handler to manage unconfigured routes.

This README helps future contributors understand how to build, run, test, and extend the server.

Project Structure:
include/
request_handler.h           - Common RequestHandler interface
echo_request_handler.h      - Example Echo handler
static_request_handler.h    - Example Static file handler
not_found_handler.h         - Default 404 handler
server.h                    - Server class and dispatch logic
session.h                   - Handles individual client sessions
src/
config_parser.cc            - Nginx-style config parser
server.cc                   - Accepts connections, dispatches to handlers
session.cc                  - Handles per-connection request/response
echo_request_handler.cc     - Implements /echo
static_request_handler.cc   - Implements /static
not_found_handler.cc        - Implements default 404 behavior
config_utils.cc             - Helper utilities for config parsing
tests/
session_test.cc
request_handler_test.cc
static_request_handler_test.cc
echo_request_handler_test.cc
configs/
server.config               - Example configuration file
test.config                 - Config used by unit tests
CMakeLists.txt
README.md

Build Instructions:
Prerequisites:

* C++17 or later
* CMake 3.15+
* Boost.Asio and Boost.Beast
* g++ or clang++
* (Optional) clang-format for style

Steps:

1. git clone [https://github.com/ucla-cs130/bayareabeavers.git](https://github.com/ucla-cs130/bayareabeavers.git)
2. cd bayareabeavers
3. mkdir build && cd build
4. cmake ..
5. make

Running the Server:

1. Edit configs/server.config if needed.
2. Run: ./webserver configs/server.config
3. Visit in browser:
   [http://localhost:8080/echo](http://localhost:8080/echo) → EchoHandler
   [http://localhost:8080/static](http://localhost:8080/static) → StaticHandler
   Any other route → 404 Not Found

Running Tests:
make test
or run directly: ./bin/unit_tests

Configuration File Format (Common API):
The configuration file uses a block-based Nginx-style syntax:

server {
listen 8080;
location /echo {
handler EchoHandler;
}
location /static {
handler StaticHandler;
root ./files;
}
location / {
handler NotFoundHandler;
}
}

Key Rules:

* server is the top-level block
* each location defines a path and handler
* arguments inside {} are key-value pairs
* listen defines the port

Dispatching:
The server builds a map of route prefixes to handler factories during initialization. The longest prefix match determines the handler. Each handler is short-lived and created per request.

Example:
static map<string, RequestHandlerFactory*> routes;
string location = Match(routes, request->url());
RequestHandlerFactory* factory = routes[location];
auto handler = factory->Create(location, request->url());
auto response = handler->handle_request(request);

RequestHandler Interface:
All handlers implement:

class RequestHandler {
public:
virtual std::unique_ptr<HttpResponse> handle_request(const HttpRequest& request) = 0;
virtual ~RequestHandler() = default;
};

handle_request returns a unique_ptr to clarify ownership.
Handlers allocate the response and transfer ownership to the caller.
Each request spawns a new handler instance (no shared state).

Example Handlers:

EchoHandler:
class EchoHandler : public RequestHandler {
public:
std::unique_ptr<HttpResponse> handle_request(const HttpRequest& req) override {
auto res = std::make_unique<HttpResponse>();
res->status_code = 200;
res->body = req.raw_data;
return res;
}
};

StaticHandler:
class StaticHandler : public RequestHandler {
public:
StaticHandler(const std::string& path, const std::string& root_dir);
std::unique_ptr<HttpResponse> handle_request(const HttpRequest& req) override;
};

NotFoundHandler (404):
class NotFoundHandler : public RequestHandler {
public:
std::unique_ptr<HttpResponse> handle_request(const HttpRequest& req) override {
auto res = std::make_unique<HttpResponse>();
res->status_code = 404;
res->body = "404 Not Found";
return res;
}
};

Adding a New Request Handler:

1. Add header and source files:
   include/my_handler.h
   src/my_handler.cc
2. Implement interface:
   #include "request_handler.h"
   class MyHandler : public RequestHandler {
   public:
   std::unique_ptr<HttpResponse> handle_request(const HttpRequest& request) override {
   auto res = std::make_unique<HttpResponse>();
   res->status_code = 200;
   res->body = "Hello from MyHandler!";
   return res;
   }
   };
3. Register the handler:
   REGISTER_HANDLER(MyHandler) =
   Registry::RegisterHandler("MyHandler", []() { return new MyHandler(); });
4. Update config:
   location /myhandler {
   handler MyHandler;
   }
5. Add test:
   TEST(MyHandlerTest, ReturnsHello) {
   MyHandler handler;
   auto req = MockRequest("/myhandler");
   auto res = handler.handle_request(req);
   EXPECT_EQ(res->status_code, 200);
   }

Style and Formatting:
clang-format -i $(find src include tests -name '*.h' -or -name '*.cc')

Contributor Quick Start:

* Clone and build project
* Review request_handler.h
* Implement your handler
* Register in config
* Add tests
* Run all tests
* Submit review in Gerrit

