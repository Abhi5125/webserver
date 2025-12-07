#include "echo_request_handler.h"
#include "request_handler.h" // For RequestHandler and shared_ptr
#include "server.h"
#include "session.h"
#include "static_request_handler.h"
#include <boost/asio.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/bind/bind.hpp>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <map>
#include <memory>
#include <thread>

using tcp = boost::asio::ip::tcp;
namespace fs = std::filesystem;

class IntegrationUnitTest : public ::testing::Test {
protected:
  boost::asio::io_service io_service_;
  short port = 12345; // Assuming a default port for tests
};

TEST_F(IntegrationUnitTest, ServerAcceptsConnection) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  server test_server(io_service_, port, std::move(handlers));

  // Start the server in a separate thread
  std::thread server_thread([&]() { io_service_.run(); });

  // Give the server time to start
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  // Try to connect as a client
  tcp::socket client_socket(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         port);
  boost::system::error_code ec;
  client_socket.connect(endpoint, ec);

  EXPECT_FALSE(ec) << "Connection failed: " << ec.message();

  // Cleanup
  client_socket.close();
  io_service_.stop();
  server_thread.join();
}

TEST_F(IntegrationUnitTest, MalformedRequestNoDelimiter) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  server test_server(io_service_, 12346, std::move(handlers));

  std::thread server_thread([&]() { io_service_.run(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  tcp::socket client_socket(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         12346);
  boost::system::error_code ec;
  client_socket.connect(endpoint, ec);
  ASSERT_FALSE(ec);

  // Send request with proper delimiter to trigger header parsing
  std::string bad_request = "GET /test\r\n\r\n"; // Missing HTTP version
  boost::asio::write(client_socket, boost::asio::buffer(bad_request));

  // Try to read response (should get 400 Bad Request)
  char response[1024];
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  size_t len = client_socket.read_some(boost::asio::buffer(response), ec);

  if (len > 0) {
    std::string resp_str(response, len);
    EXPECT_TRUE(resp_str.find("400") != std::string::npos);
  }

  client_socket.close();
  io_service_.stop();
  server_thread.join();
}

TEST_F(IntegrationUnitTest, InvalidContentLength) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  server test_server(io_service_, 12347, std::move(handlers));

  std::thread server_thread([&]() { io_service_.run(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  tcp::socket client_socket(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         12347);
  boost::system::error_code ec;
  client_socket.connect(endpoint, ec);
  ASSERT_FALSE(ec);

  // Send request with invalid Content-Length
  std::string bad_request =
      "POST /test HTTP/1.1\r\nContent-Length: invalid\r\n\r\n";
  boost::asio::write(client_socket, boost::asio::buffer(bad_request));

  // Try to read response (should get 400 Bad Request)
  char response[1024];
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  size_t len = client_socket.read_some(boost::asio::buffer(response), ec);

  if (len > 0) {
    std::string resp_str(response, len);
    EXPECT_TRUE(resp_str.find("400") != std::string::npos);
  }

  client_socket.close();
  io_service_.stop();
  server_thread.join();
}

TEST_F(IntegrationUnitTest, MultipleConcurrentConnections) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  server test_server(io_service_, port, std::move(handlers));

  std::thread server_thread([&]() { io_service_.run(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  // Connect multiple clients
  tcp::socket client1(io_service_);
  tcp::socket client2(io_service_);
  tcp::socket client3(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         port);

  boost::system::error_code ec1, ec2, ec3;
  client1.connect(endpoint, ec1);
  client2.connect(endpoint, ec2);
  client3.connect(endpoint, ec3);

  EXPECT_FALSE(ec1);
  EXPECT_FALSE(ec2);
  EXPECT_FALSE(ec3);

  // Cleanup
  client1.close();
  client2.close();
  client3.close();
  io_service_.stop();
  server_thread.join();
}

TEST_F(IntegrationUnitTest, IncompleteRequest) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  server test_server(io_service_, port, std::move(handlers));

  std::thread server_thread([&]() { io_service_.run(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  tcp::socket client_socket(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         port);
  boost::system::error_code ec;
  client_socket.connect(endpoint, ec);
  EXPECT_FALSE(ec);

  // Send incomplete request, e.g., "GET / HTTP/1.1\r\n" without \r\n\r\n
  std::string incomplete_request = "GET / HTTP/1.1\r\n";
  boost::asio::write(client_socket, boost::asio::buffer(incomplete_request));

  // Wait a bit and check if server handles it (perhaps expect no crash or log
  // error)
  std::this_thread::sleep_for(std::chrono::milliseconds(500));

  // Cleanup
  client_socket.close();
  io_service_.stop();
  server_thread.join();
}

TEST_F(IntegrationUnitTest, RequestWithEchoHandler) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/echo"] = std::make_shared<SimpleFactory<EchoHandler>>("/echo");
  server test_server(io_service_, 12348, std::move(handlers));

  std::thread server_thread([&]() { io_service_.run(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  tcp::socket client_socket(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         12348);
  boost::system::error_code ec;
  client_socket.connect(endpoint, ec);
  ASSERT_FALSE(ec);

  // Send valid request to echo handler
  std::string request = "GET /echo/test HTTP/1.1\r\nHost: localhost\r\n\r\n";
  boost::asio::write(client_socket, boost::asio::buffer(request));

  // Read response
  char response[2048];
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  size_t len = client_socket.read_some(boost::asio::buffer(response), ec);

  if (len > 0) {
    std::string resp_str(response, len);
    EXPECT_TRUE(resp_str.find("200") != std::string::npos);
  }

  client_socket.close();
  io_service_.stop();
  server_thread.join();
}

TEST_F(IntegrationUnitTest, RequestToNonExistentPath) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/echo"] = std::make_shared<SimpleFactory<EchoHandler>>("/echo");
  server test_server(io_service_, 12349, std::move(handlers));

  std::thread server_thread([&]() { io_service_.run(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  tcp::socket client_socket(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         12349);
  boost::system::error_code ec;
  client_socket.connect(endpoint, ec);
  ASSERT_FALSE(ec);

  // Send request to non-existent path
  std::string request = "GET /nonexistent HTTP/1.1\r\nHost: localhost\r\n\r\n";
  boost::asio::write(client_socket, boost::asio::buffer(request));

  // Read response (should get 404)
  char response[2048];
  std::this_thread::sleep_for(std::chrono::milliseconds(200));
  size_t len = client_socket.read_some(boost::asio::buffer(response), ec);

  if (len > 0) {
    std::string resp_str(response, len);
    EXPECT_TRUE(resp_str.find("404") != std::string::npos);
  }

  client_socket.close();
  io_service_.stop();
  server_thread.join();
}

TEST_F(IntegrationUnitTest, PostRequestWithBody) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/echo"] = std::make_shared<SimpleFactory<EchoHandler>>("/echo");
  server test_server(io_service_, 12350, std::move(handlers));

  std::thread server_thread([&]() { io_service_.run(); });
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  tcp::socket client_socket(io_service_);
  tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                         12350);
  boost::system::error_code ec;
  client_socket.connect(endpoint, ec);
  ASSERT_FALSE(ec);

  // Send POST request with body
  std::string body = "test body content";
  std::string request = "POST /echo HTTP/1.1\r\n"
                        "Content-Length: " +
                        std::to_string(body.length()) +
                        "\r\n"
                        "\r\n" +
                        body;
  boost::asio::write(client_socket, boost::asio::buffer(request));

  // Read response
  char response[2048];
  std::this_thread::sleep_for(std::chrono::milliseconds(300));
  size_t len = client_socket.read_some(boost::asio::buffer(response), ec);

  if (len > 0) {
    std::string resp_str(response, len);
    EXPECT_TRUE(resp_str.find("200") != std::string::npos);
  }

  client_socket.close();
  io_service_.stop();
  server_thread.join();
}