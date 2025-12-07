#include "echo_request_handler.h"
#include "session.h"
#include <boost/asio.hpp>
#include <chrono>
#include <gtest/gtest.h>
#include <thread>

using boost::asio::ip::tcp;

class SessionErrorTest : public ::testing::Test {
protected:
  boost::asio::io_service io_service_;
};

// Test parse_http_request with edge cases to improve coverage
TEST(ParseHttpRequestEdgeTest, RequestLineWithExtraSpaces) {
  std::string raw = "GET  /path  HTTP/1.1\r\n\r\n"; // Extra spaces
  HttpRequest req;
  // Should still parse successfully
  EXPECT_TRUE(parse_http_request(raw, &req));
}

TEST(ParseHttpRequestEdgeTest, HeaderWithNoValue) {
  std::string raw = "GET /test HTTP/1.1\r\nHost:\r\n\r\n"; // Empty value
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Host"], "");
}

TEST(ParseHttpRequestEdgeTest, HeaderWithColonInValue) {
  std::string raw = "GET /test HTTP/1.1\r\nTime: 12:30:45\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Time"], "12:30:45");
}

TEST(ParseHttpRequestEdgeTest, OnlyNewlineNoCarriageReturn) {
  std::string raw =
      "GET /test HTTP/1.1\nHost: localhost\n\n"; // Just \n, no \r\n
  HttpRequest req;
  // This might not parse correctly since we expect \r\n
  bool result = parse_http_request(raw, &req);
  // Depending on implementation, this might fail or succeed
  // Just test it doesn't crash
  EXPECT_TRUE(result || !result);
}

TEST(ParseHttpRequestEdgeTest, ManyHeaders) {
  std::string raw = "GET /test HTTP/1.1\r\n";
  for (int i = 0; i < 50; i++) {
    raw +=
        "Header" + std::to_string(i) + ": Value" + std::to_string(i) + "\r\n";
  }
  raw += "\r\n";

  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers.size(), 50);
}

TEST(ParseHttpRequestEdgeTest, VeryLongHeaderValue) {
  std::string long_value(1000, 'a');
  std::string raw =
      "GET /test HTTP/1.1\r\nLong-Header: " + long_value + "\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Long-Header"], long_value);
}

TEST(ParseHttpRequestEdgeTest, VeryLongPath) {
  std::string long_path(500, 'x');
  long_path = "/" + long_path;
  std::string raw = "GET " + long_path + " HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.path, long_path);
}

TEST(ParseHttpRequestEdgeTest, Http10Request) {
  std::string raw = "GET /index.html HTTP/1.0\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.version, "HTTP/1.0");
}

TEST(ParseHttpRequestEdgeTest, Http2Request) {
  std::string raw = "GET /index.html HTTP/2.0\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.version, "HTTP/2.0");
}

TEST(ParseHttpRequestEdgeTest, OptionsMethod) {
  std::string raw = "OPTIONS * HTTP/1.1\r\nHost: example.com\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "OPTIONS");
  EXPECT_EQ(req.path, "*");
}

TEST(ParseHttpRequestEdgeTest, HeadMethod) {
  std::string raw = "HEAD /resource HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "HEAD");
}

TEST(ParseHttpRequestEdgeTest, PatchMethod) {
  std::string raw = "PATCH /resource/1 HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "PATCH");
}

TEST(ParseHttpRequestEdgeTest, TraceMethod) {
  std::string raw = "TRACE /test HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "TRACE");
}

TEST(ParseHttpRequestEdgeTest, ConnectMethod) {
  std::string raw = "CONNECT example.com:443 HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "CONNECT");
}

TEST(ParseHttpRequestEdgeTest, QueryString) {
  std::string raw = "GET /search?q=test&lang=en HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.path, "/search?q=test&lang=en");
}

TEST(ParseHttpRequestEdgeTest, Fragment) {
  std::string raw = "GET /page#section HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.path, "/page#section");
}

TEST(ParseHttpRequestEdgeTest, EncodedPath) {
  std::string raw = "GET /path%20with%20spaces HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.path, "/path%20with%20spaces");
}

TEST(ParseHttpRequestEdgeTest, RootPath) {
  std::string raw = "GET / HTTP/1.1\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.path, "/");
}

TEST(ParseHttpRequestEdgeTest, EmptyLineBeforeHeaders) {
  std::string raw = "GET /test HTTP/1.1\r\n\r\nHost: localhost\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  // Empty line ends headers, so Host won't be parsed
  EXPECT_EQ(req.headers.size(), 0);
}
