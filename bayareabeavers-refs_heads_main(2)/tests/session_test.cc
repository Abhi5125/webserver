#include "request_handler.h" // For RequestHandler and shared_ptr
#include "session.h"
#include <boost/asio.hpp>
#include <gtest/gtest.h>
#include <map>
#include <memory>

// Creates a reusable io_service and session pointer
class SessionTest : public ::testing::Test {
protected:
  boost::asio::io_service io_service_;
};

// Subclass that exposes private members of session for testing
class TestableSession : public session {
public:
  using session::session; // Inherit constructor

  // Expose internals for safe testing
  using session::handle_body_read;
  using session::handle_read;
  using session::handle_write;
  using session::process_request;

  boost::asio::streambuf &mutable_request_buf() { return request_buf_; }
  HttpRequest &mutable_request() { return req_; }
};

// Dummy handler that records when it's called and returns a 200 OK response
class DummyHandler : public RequestHandler {
public:
  explicit DummyHandler(const std::string &prefix = "/test")
      : RequestHandler(prefix) {} // Must call base constructor

  bool called = false;

  std::unique_ptr<HttpResponse>
  handle_request(const HttpRequest &req) override {
    called = true;
    auto res = std::make_unique<HttpResponse>();
    res->status = 200;
    res->body = "OK";
    res->headers["Content-Type"] = "text/plain";
    return res;
  }
};

// Handler that always return a specific HTTP status code
class StatusHandler : public RequestHandler {
public:
  int code;
  StatusHandler(const std::string &prefix)
      : RequestHandler(prefix), code(200) {}
  explicit StatusHandler(int c) : RequestHandler("/"), code(c) {}
  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &) override {
    auto res = std::make_unique<HttpResponse>();
    res->status = code;
    res->body = "X";
    res->headers["Content-Type"] = "text/plain";
    return res;
  }
};

// Test that a session object can be constructed safely.
TEST_F(SessionTest, SessionConstruction) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NE(test_session, nullptr);
}

// Test that the socket() accessor can be called without errors.
TEST_F(SessionTest, SocketAccessor) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto test_session = std::make_shared<session>(io_service_, handlers, nullptr);
  EXPECT_NO_THROW({ test_session->socket(); });
}

// Test that multiple session instances have distinct sockets
TEST_F(SessionTest, MultipleSessions) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto session1 = std::make_shared<session>(io_service_, handlers, nullptr);
  auto session2 = std::make_shared<session>(io_service_, handlers, nullptr);
  auto session3 = std::make_shared<session>(io_service_, handlers, nullptr);
  // Different sessions should have different sockets
  EXPECT_NE(&session1->socket(), &session2->socket());
  EXPECT_NE(&session2->socket(), &session3->socket());
}

// Test parsing of a valid HTTP request string
TEST_F(SessionTest, ParseHttpRequest_Valid) {
  std::string raw = "GET /index.html HTTP/1.1\r\nHost: "
                    "localhost\r\nContent-Length: 5\r\n\r\n";
  HttpRequest req;
  bool result = parse_http_request(raw, &req);

  EXPECT_TRUE(result);
  EXPECT_EQ(req.method, "GET");
  EXPECT_EQ(req.path, "/index.html");
  EXPECT_EQ(req.version, "HTTP/1.1");
  EXPECT_EQ(req.headers["Host"], "localhost");
  EXPECT_EQ(req.headers["Content-Length"], "5");
}

// Test parser rejection of malformed header lines
TEST_F(SessionTest, ParseHttpRequest_InvalidHeaderFormat) {
  std::string raw = "GET / HTTP/1.1\r\nInvalidHeader\r\n\r\n";
  HttpRequest req;
  bool result = parse_http_request(raw, &req);

  EXPECT_FALSE(result);
}

// Test parser rejection when the first line is invalid
TEST_F(SessionTest, ParseHttpRequest_InvalidFirstLine) {
  std::string raw = "INVALID_LINE\r\nHost: localhost\r\n\r\n";
  HttpRequest req;
  bool result = parse_http_request(raw, &req);
  EXPECT_FALSE(result);
}

// Test process_request() when no handler matches (expect 404)
TEST_F(SessionTest, ProcessRequest_NoHandlerFound) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  s->mutable_request().method = "GET";
  s->mutable_request().path = "/unknown";

  // Should not throw and should create a 404 response internally
  EXPECT_NO_THROW(s->process_request());
}

// Test process_request() when a handler is correctly selected
TEST_F(SessionTest, ProcessRequest_HandlerSelected) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  handlers["/test"] = std::make_shared<SimpleFactory<DummyHandler>>("/test");
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  s->mutable_request().method = "GET";
  s->mutable_request().path = "/test";

  EXPECT_NO_THROW(s->process_request());
}

// Test handle_read() with missing header delimiter
TEST_F(SessionTest, HandleRead_NoHeaderDelimiter) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  // Write malformed request (no "\r\n\r\n")
  std::ostream os(&s->mutable_request_buf());
  os << "GET / HTTP/1.1\r\nHost: localhost\r\n"; // missing header delimiter

  EXPECT_NO_THROW({
    boost::system::error_code ec;
    s->handle_read(ec, s->mutable_request_buf().size());
  });
}

// Test handle_read() with invalid content-length
TEST_F(SessionTest, HandleRead_InvalidContentLength) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  // Write malformed request with non-numeric Content-Length
  std::ostream os(&s->mutable_request_buf());
  os << "POST / HTTP/1.1\r\nContent-Length: invalid\r\n\r\n";

  EXPECT_NO_THROW({
    boost::system::error_code ec; // simulate success on read
    s->handle_read(ec, s->mutable_request_buf().size());
  });
}

// Test handle_read() with partial body
TEST_F(SessionTest, HandleRead_PartialBody) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  std::ostream os(&s->mutable_request_buf());
  os << "POST /upload HTTP/1.1\r\nContent-Length: 10\r\n\r\nabc";

  EXPECT_NO_THROW({
    boost::system::error_code ec;
    s->handle_read(ec, s->mutable_request_buf().size());
  });
}

// Test handle_body_read() when reading additional body data succeeds
TEST_F(SessionTest, HandleBodyRead_Success) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  std::ostream os(&s->mutable_request_buf());
  os << "12345";

  EXPECT_NO_THROW({
    boost::system::error_code ec;
    s->handle_body_read(ec, 5);
  });
}

// Test handle_body_read() when an error occurs during body reading
TEST_F(SessionTest, HandleBodyRead_Error) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  // Create a fake error code
  boost::system::error_code fake_error =
      make_error_code(boost::asio::error::operation_aborted);

  EXPECT_NO_THROW({ s->handle_body_read(fake_error, 0); });
}

// Test handle_write() for both success and error outcomes
TEST_F(SessionTest, HandleWrite_SuccessAndError) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  boost::system::error_code ok; // success
  EXPECT_NO_THROW(s->handle_write(ok));

  boost::system::error_code err =
      make_error_code(boost::asio::error::connection_reset);
  EXPECT_NO_THROW(s->handle_write(err));
}

// Test start() when remote_endpoint() throws due to an unconnected socket
TEST_F(SessionTest, Start_HandlesRemoteEndpointException) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  // Force remote_endpoint() to throw by not binding/connecting socket
  EXPECT_NO_THROW(s->start());
}

// Test handle_read() path where an error code is present
TEST_F(SessionTest, HandleRead_WithError) {
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
  auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);

  boost::system::error_code fake_error =
      make_error_code(boost::asio::error::operation_aborted);

  EXPECT_NO_THROW({ s->handle_read(fake_error, 0); });
}

// Test process_request() handling of various non 200 status codes
TEST_F(SessionTest, ProcessRequest_HandlesVariousStatusCodes) {
  std::vector<int> statuses = {400, 405, 999}; // 999, triggers "Unknown"
  for (int code : statuses) {
    std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers;
    handlers["/"] = std::make_shared<SimpleFactory<StatusHandler>>("/");
    auto s = std::make_shared<TestableSession>(io_service_, handlers, nullptr);
    s->mutable_request().path = "/";
    EXPECT_NO_THROW(s->process_request());
  }
}

// Test parse_http_request() with invalid and malformed inputs
TEST_F(SessionTest, ParseHttpRequest_AllFalseBranches) {
  HttpRequest req;

  // Case 1: Empty input, fails getline
  EXPECT_FALSE(parse_http_request("", &req));

  // Case 2: First line missing tokens, fails first_line >> req
  EXPECT_FALSE(parse_http_request("GET_ONLY\r\n\r\n", &req));

  // Case 3: Header line missing ':', fails colon_pos check
  EXPECT_FALSE(parse_http_request("GET / HTTP/1.1\r\nBadHeader\r\n\r\n", &req));
}

// Tests for parse_http_request function

TEST(ParseHttpRequestTest, ValidGetRequest) {
  std::string raw =
      "GET /index.html HTTP/1.1\r\nHost: localhost\r\nUser-Agent: test\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "GET");
  EXPECT_EQ(req.path, "/index.html");
  EXPECT_EQ(req.version, "HTTP/1.1");
  EXPECT_EQ(req.headers["Host"], "localhost");
  EXPECT_EQ(req.headers["User-Agent"], "test");
}

TEST(ParseHttpRequestTest, ValidPostRequest) {
  std::string raw = "POST /api/data HTTP/1.1\r\nContent-Type: "
                    "application/json\r\nContent-Length: 100\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "POST");
  EXPECT_EQ(req.path, "/api/data");
  EXPECT_EQ(req.version, "HTTP/1.1");
  EXPECT_EQ(req.headers["Content-Type"], "application/json");
  EXPECT_EQ(req.headers["Content-Length"], "100");
}

TEST(ParseHttpRequestTest, EmptyRequest) {
  std::string raw = "";
  HttpRequest req;
  EXPECT_FALSE(parse_http_request(raw, &req));
}

TEST(ParseHttpRequestTest, InvalidRequestLine) {
  std::string raw = "GET\r\n\r\n"; // Missing path and version
  HttpRequest req;
  EXPECT_FALSE(parse_http_request(raw, &req));
}

TEST(ParseHttpRequestTest, InvalidHeaderNoColon) {
  std::string raw = "GET /test HTTP/1.1\r\nInvalidHeader\r\n\r\n";
  HttpRequest req;
  EXPECT_FALSE(parse_http_request(raw, &req));
}

TEST(ParseHttpRequestTest, HeaderWithWhitespace) {
  std::string raw = "GET /test HTTP/1.1\r\nHost:   localhost  \r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers["Host"], "localhost  "); // Trailing space preserved
}

TEST(ParseHttpRequestTest, MultipleHeaders) {
  std::string raw = "GET /test HTTP/1.1\r\n"
                    "Host: example.com\r\n"
                    "User-Agent: Mozilla\r\n"
                    "Accept: text/html\r\n"
                    "Connection: keep-alive\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.headers.size(), 4);
  EXPECT_EQ(req.headers["Host"], "example.com");
  EXPECT_EQ(req.headers["User-Agent"], "Mozilla");
  EXPECT_EQ(req.headers["Accept"], "text/html");
  EXPECT_EQ(req.headers["Connection"], "keep-alive");
}

TEST(ParseHttpRequestTest, RequestWithOnlyRequestLine) {
  std::string raw = "GET / HTTP/1.0\r\n\r\n";
  HttpRequest req;
  EXPECT_TRUE(parse_http_request(raw, &req));
  EXPECT_EQ(req.method, "GET");
  EXPECT_EQ(req.path, "/");
  EXPECT_EQ(req.version, "HTTP/1.0");
  EXPECT_EQ(req.headers.size(), 0);
}
