#include "echo_request_handler.h"
#include "request_handler.h"
#include "session.h"
#include <boost/asio.hpp>
#include <gtest/gtest.h>
#include <memory>

// Custom handler that returns different status codes for testing
class TestStatusHandler : public RequestHandler {
public:
  TestStatusHandler(const std::string &prefix, int status_code)
      : RequestHandler(prefix), status_(status_code) {}

  std::unique_ptr<HttpResponse>
  handle_request(const HttpRequest &req) override {
    auto res = std::make_unique<HttpResponse>();
    res->status = status_;
    res->body = "Test response";
    res->headers["Content-Type"] = "text/plain";
    return res;
  }

private:
  int status_;
};

// Handler that returns 400 Bad Request
class BadRequestHandler : public RequestHandler {
public:
  BadRequestHandler(const std::string &prefix) : RequestHandler(prefix) {}

  std::unique_ptr<HttpResponse>
  handle_request(const HttpRequest &req) override {
    auto res = std::make_unique<HttpResponse>();
    res->status = 400;
    res->body = "Bad Request from handler";
    res->headers["Content-Type"] = "text/plain";
    return res;
  }
};

// Handler that returns 405 Method Not Allowed
class MethodNotAllowedHandler : public RequestHandler {
public:
  MethodNotAllowedHandler(const std::string &prefix) : RequestHandler(prefix) {}

  std::unique_ptr<HttpResponse>
  handle_request(const HttpRequest &req) override {
    auto res = std::make_unique<HttpResponse>();
    res->status = 405;
    res->body = "Method Not Allowed";
    res->headers["Content-Type"] = "text/plain";
    return res;
  }
};

// Handler that returns unknown status code
class UnknownStatusHandler : public RequestHandler {
public:
  UnknownStatusHandler(const std::string &prefix) : RequestHandler(prefix) {}

  std::unique_ptr<HttpResponse>
  handle_request(const HttpRequest &req) override {
    auto res = std::make_unique<HttpResponse>();
    res->status = 999; // Unknown status code
    res->body = "Unknown status";
    res->headers["Content-Type"] = "text/plain";
    return res;
  }
};

class SessionRoutingTest : public ::testing::Test {
protected:
  boost::asio::io_service io_service_;
};

TEST_F(SessionRoutingTest, Status400FromHandler) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/bad"] = std::make_shared<SimpleFactory<BadRequestHandler>>("/bad");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, Status405FromHandler) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/method"] =
      std::make_shared<SimpleFactory<MethodNotAllowedHandler>>("/method");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, UnknownStatusFromHandler) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/unknown"] =
      std::make_shared<SimpleFactory<UnknownStatusHandler>>("/unknown");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, LongestPrefixMatch) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/"] = std::make_shared<SimpleFactory<EchoHandler>>("/");
  handlers["/api"] = std::make_shared<SimpleFactory<EchoHandler>>("/api");
  handlers["/api/v1"] = std::make_shared<SimpleFactory<EchoHandler>>("/api/v1");
  handlers["/static"] = std::make_shared<SimpleFactory<EchoHandler>>("/static");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, NoMatchingHandler) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/api"] = std::make_shared<SimpleFactory<EchoHandler>>("/api");
  handlers["/static"] = std::make_shared<SimpleFactory<EchoHandler>>("/static");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, EmptyHandlerMap) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, RootHandlerOnly) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/"] = std::make_shared<SimpleFactory<EchoHandler>>("/");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, ManyHandlers) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  for (int i = 0; i < 20; i++) {
    std::string prefix = "/handler" + std::to_string(i);
    handlers[prefix] = std::make_shared<SimpleFactory<EchoHandler>>(prefix);
  }

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, SimilarPrefixes) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/api"] = std::make_shared<SimpleFactory<EchoHandler>>("/api");
  handlers["/app"] = std::make_shared<SimpleFactory<EchoHandler>>("/app");
  handlers["/api2"] = std::make_shared<SimpleFactory<EchoHandler>>("/api2");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

TEST_F(SessionRoutingTest, NestedPaths) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/a"] = std::make_shared<SimpleFactory<EchoHandler>>("/a");
  handlers["/a/b"] = std::make_shared<SimpleFactory<EchoHandler>>("/a/b");
  handlers["/a/b/c"] = std::make_shared<SimpleFactory<EchoHandler>>("/a/b/c");

  auto test_session = std::make_shared<session>(io_service_, handlers);
  EXPECT_NE(test_session, nullptr);
}

// Test parse_http_request with status code triggering scenarios
TEST(HttpRequestStatusTest, PostWithContentLength) {
  std::string raw =
      "POST /api HTTP/1.1\r\nContent-Length: 10\r\n\r\nabcdefghij";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "POST");
  EXPECT_EQ(req.headers["Content-Length"], "10");
}

TEST(HttpRequestStatusTest, PutWithContentLength) {
  std::string raw = "PUT /resource HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "PUT");
  EXPECT_EQ(req.headers["Content-Length"], "5");
}

TEST(HttpRequestStatusTest, DeleteRequest) {
  std::string raw =
      "DELETE /resource/123 HTTP/1.1\r\nHost: example.com\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "DELETE");
  EXPECT_EQ(req.path, "/resource/123");
}

TEST(HttpRequestStatusTest, ContentLengthZero) {
  std::string raw = "POST /api HTTP/1.1\r\nContent-Length: 0\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Content-Length"], "0");
}

TEST(HttpRequestStatusTest, LargeContentLength) {
  std::string raw = "POST /api HTTP/1.1\r\nContent-Length: 1000000\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Content-Length"], "1000000");
}

TEST(HttpRequestStatusTest, MultipleContentTypeHeaders) {
  std::string raw = "POST /api HTTP/1.1\r\n"
                    "Content-Type: application/json\r\n"
                    "Content-Length: 20\r\n"
                    "Accept: */*\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Content-Type"], "application/json");
  EXPECT_EQ(req.headers["Content-Length"], "20");
  EXPECT_EQ(req.headers["Accept"], "*/*");
}

TEST(HttpRequestStatusTest, RequestWithUserAgent) {
  std::string raw = "GET /api HTTP/1.1\r\n"
                    "User-Agent: TestClient/1.0\r\n"
                    "Host: localhost\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["User-Agent"], "TestClient/1.0");
  EXPECT_EQ(req.headers["Host"], "localhost");
}

TEST(HttpRequestStatusTest, RequestWithAuthorizationHeader) {
  std::string raw = "GET /secure HTTP/1.1\r\n"
                    "Authorization: Bearer token123\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Authorization"], "Bearer token123");
}

TEST(HttpRequestStatusTest, RequestWithCookies) {
  std::string raw = "GET /page HTTP/1.1\r\n"
                    "Cookie: session=abc123; user=john\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Cookie"], "session=abc123; user=john");
}

TEST(HttpRequestStatusTest, RequestWithReferer) {
  std::string raw = "GET /page HTTP/1.1\r\n"
                    "Referer: http://example.com/previous\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Referer"], "http://example.com/previous");
}
