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
  EXPECT_NO_THROW({ server s(io_service_, port, std::move(handlers)); });
}

TEST_F(ServerTest, DifferentPorts) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers1;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers2;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers3;
  EXPECT_NO_THROW({
    server s1(io_service_, 12346, std::move(handlers1));
    server s2(io_service_, 12347, std::move(handlers2));
    server s3(io_service_, 12348, std::move(handlers3));
  });
}

TEST_F(ServerTest, HighPort) {
  short port = 65535;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  EXPECT_NO_THROW({ server s(io_service_, port, std::move(handlers)); });
}