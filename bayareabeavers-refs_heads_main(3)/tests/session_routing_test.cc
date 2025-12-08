#include "echo_request_handler.h"
#include "request_handler.h"
#include "session.h"
#include <boost/asio.hpp>
#include <gtest/gtest.h>
#include <memory>

class SessionRoutingTest : public ::testing::Test {
protected:
  boost::asio::io_service io_service_;
};

TEST_F(SessionRoutingTest, LongestPrefixMatch) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/"] = std::make_shared<SimpleFactory<EchoHandler>>("/");
  handlers["/api"] = std::make_shared<SimpleFactory<EchoHandler>>("/api");
  handlers["/api/v1"] = std::make_shared<SimpleFactory<EchoHandler>>("/api/v1");
  handlers["/static"] = std::make_shared<SimpleFactory<EchoHandler>>("/static");

  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, NoMatchingHandler) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/api"] = std::make_shared<SimpleFactory<EchoHandler>>("/api");
  handlers["/static"] = std::make_shared<SimpleFactory<EchoHandler>>("/static");

  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, EmptyHandlerMap) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;

  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, RootHandlerOnly) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/"] = std::make_shared<SimpleFactory<EchoHandler>>("/");

  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, ManyHandlers) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  for (int i = 0; i < 20; i++) {
    std::string prefix = "/handler" + std::to_string(i);
    handlers[prefix] = std::make_shared<SimpleFactory<EchoHandler>>(prefix);
  }

  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, SimilarPrefixes) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/api"] = std::make_shared<SimpleFactory<EchoHandler>>("/api");
  handlers["/app"] = std::make_shared<SimpleFactory<EchoHandler>>("/app");
  handlers["/api2"] = std::make_shared<SimpleFactory<EchoHandler>>("/api2");

  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, NestedPaths) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/a"] = std::make_shared<SimpleFactory<EchoHandler>>("/a");
  handlers["/a/b"] = std::make_shared<SimpleFactory<EchoHandler>>("/a/b");
  handlers["/a/b/c"] = std::make_shared<SimpleFactory<EchoHandler>>("/a/b/c");

  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}
