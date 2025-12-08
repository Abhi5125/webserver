#include "config_utils.h"
#include "echo_request_handler.h"
#include "server.h"
#include "sleep_request_handler.h"
#include "gtest/gtest.h"
#include <boost/asio.hpp>
#include <boost/bind/bind.hpp>
#include <chrono>
#include <future>
#include <thread>
#include <vector>

using boost::asio::ip::tcp;

class MultiThreadedTest : public ::testing::Test {
protected:
  void SetUp() override {
    // Setup server configuration
    server_config_.port = 0; // Let the OS choose a port
    server_config_.handlers["/echo"] =
        std::make_shared<EchoHandlerFactory>("/echo");
    server_config_.handlers["/sleep"] =
        std::make_shared<SimpleFactory<SleepHandler>>("/sleep");
  }

  void TearDown() override {
    if (io_service_) {
      io_service_->stop();
    }
    if (server_thread_.joinable()) {
      server_thread_.join();
    }
    for (auto &t : worker_threads_) {
      if (t.joinable()) {
        t.join();
      }
    }
  }

  void StartServer() {
    io_service_ = std::make_unique<boost::asio::io_service>();
    // Update the config with the port (which is 0)
    server_config_.port = 0;
    // We can't easily pass the map member because we need to move it or copy it
    // into a new ServerConfig if the constructor takes config by value/ref.
    // However, server_config_ is already a ServerConfig member of this class.
    // The previous code was: server_ = std::make_unique<server>(*io_service_,
    // server_config_.port, server_config_.handlers);

    // We need to pass a complete ServerConfig object.
    // Since server takes `const ServerConfig&`, we can just pass server_config_
    // IF server_config_ has all the right data.
    // The SetUp() sets handlers and port=0.
    // Note: The previous code was implicitly copying/moving handlers.
    // Let's just pass server_config_.
    server_ = std::make_unique<server>(*io_service_, server_config_);

    // Get the assigned port
    tcp::acceptor &acceptor = server_->get_acceptor();
    port_ = acceptor.local_endpoint().port();

    // Start worker threads
    int thread_count = 2; // At least 2 threads for this test
    for (int i = 0; i < thread_count; ++i) {
      worker_threads_.emplace_back([this]() { io_service_->run(); });
    }
  }

  std::string SendRequest(const std::string &path) {
    boost::asio::io_service io_service;
    tcp::socket socket(io_service);
    tcp::endpoint endpoint(boost::asio::ip::address::from_string("127.0.0.1"),
                           port_);

    try {
      socket.connect(endpoint);
    } catch (std::exception &e) {
      return "Connection Failed: " + std::string(e.what());
    }

    std::string request =
        "GET " + path + " HTTP/1.1\r\nHost: localhost\r\n\r\n";
    boost::asio::write(socket, boost::asio::buffer(request));

    boost::asio::streambuf response;
    boost::asio::read_until(socket, response, "\r\n");
    std::istream response_stream(&response);
    std::string http_version;
    unsigned int status_code;
    std::string status_message;
    response_stream >> http_version >> status_code;
    std::getline(response_stream, status_message);

    return std::to_string(status_code);
  }

  ServerConfig server_config_;
  std::unique_ptr<boost::asio::io_service> io_service_;
  std::unique_ptr<server> server_;
  std::vector<std::thread> worker_threads_;
  std::thread server_thread_;
  short port_;
};

TEST_F(MultiThreadedTest, ConcurrentRequests) {
  StartServer();

  // Launch sleep request asynchronously
  auto sleep_future = std::async(std::launch::async,
                                 [this]() { return SendRequest("/sleep"); });

  // Small delay to ensure sleep request reaches the server first
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  // Launch echo request
  auto start = std::chrono::steady_clock::now();
  std::string echo_status = SendRequest("/echo");
  auto end = std::chrono::steady_clock::now();

  std::chrono::duration<double> elapsed = end - start;

  // Verify echo request returned quickly (well under the 3s sleep time)
  EXPECT_EQ(echo_status, "200");
  EXPECT_LT(elapsed.count(), 2.0); // Should be very fast, < 0.1s typically

  // Verify sleep request also succeeded eventually
  EXPECT_EQ(sleep_future.get(), "200");
}
