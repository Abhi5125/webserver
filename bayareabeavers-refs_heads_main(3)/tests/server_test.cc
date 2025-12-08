#include "config_utils.h"    // For ServerConfig
#include "request_handler.h" // For RequestHandler and shared_ptr
#include "server.h"
#include <boost/asio.hpp>
#include <gtest/gtest.h>
#include <map>
#include <memory>

class ServerTest : public ::testing::Test {
protected:
  boost::asio::io_service io_service_;
};

TEST_F(ServerTest, ServerConstruction) {
  short port = 12345;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  ServerConfig config;
  config.port = port;
  config.handlers = std::move(handlers);
  EXPECT_NO_THROW({ server s(io_service_, config); });
}

TEST_F(ServerTest, DifferentPorts) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers1;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers2;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers3;

  ServerConfig config1, config2, config3;
  config1.port = 12346;
  config1.handlers = std::move(handlers1);
  config2.port = 12347;
  config2.handlers = std::move(handlers2);
  config3.port = 12348;
  config3.handlers = std::move(handlers3);

  EXPECT_NO_THROW({
    server s1(io_service_, config1);
    server s2(io_service_, config2);
    server s3(io_service_, config3);
  });
}

TEST_F(ServerTest, HighPort) {
  short port = 65535;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  ServerConfig config;
  config.port = port;
  config.handlers = std::move(handlers);
  EXPECT_NO_THROW({ server s(io_service_, config); });
}