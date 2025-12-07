#include "echo_request_handler.h"
#include "static_request_handler.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <map>
#include <string>

namespace fs = std::filesystem;

// Test fixture for shared setup
class RequestHandlerTest : public ::testing::Test {
protected:
  void SetUp() override {
    // Create a temp directory for static files
    temp_dir = fs::temp_directory_path() / "webserver_test";
    fs::create_directory(temp_dir);

    // Create a sample file
    std::ofstream file(temp_dir / "test.txt");
    file << "Hello, world!";
    file.close();

    // Create index.html
    std::ofstream index(temp_dir / "index.html");
    index << "<html><body>Index</body></html>";
    index.close();
  }

  void TearDown() override { fs::remove_all(temp_dir); }

  fs::path temp_dir;
};

// EchoHandler tests

TEST_F(RequestHandlerTest, ValidEchoRequest) {
  EchoHandler handler("/echo");
  HttpRequest req;
  req.method = "GET";
  req.path = "/echo/test";
  req.version = "HTTP/1.1";
  req.headers["Host"] = "localhost";
  req.body = "body content";

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->headers["Content-Type"], "text/plain");
  EXPECT_TRUE(res->body.find("GET /echo/test HTTP/1.1") != std::string::npos);
  EXPECT_TRUE(res->body.find("Host: localhost") != std::string::npos);
  EXPECT_TRUE(res->body.find("body content") != std::string::npos);
}

TEST_F(RequestHandlerTest, EmptyEchoRequest) {
  EchoHandler handler("/echo");
  HttpRequest req;
  req.method = "";
  req.path = "";
  req.version = "";

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "  \r\n\r\n"); // Expected output for empty fields
}

TEST_F(RequestHandlerTest, PostEchoWithBody) {
  EchoHandler handler("/echo");
  HttpRequest req;
  req.method = "POST";
  req.path = "/echo";
  req.version = "HTTP/1.1";
  req.headers["Content-Type"] = "application/json";
  req.body = "{\"key\": \"value\"}";

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200);
  EXPECT_TRUE(res->body.find("POST /echo HTTP/1.1") != std::string::npos);
  EXPECT_TRUE(res->body.find("Content-Type: application/json") !=
              std::string::npos);
  EXPECT_TRUE(res->body.find("{\"key\": \"value\"}") != std::string::npos);
}

TEST_F(RequestHandlerTest, EchoWithMultipleHeaders) {
  EchoHandler handler("/echo");
  HttpRequest req;
  req.method = "GET";
  req.path = "/echo/test";
  req.version = "HTTP/1.1";
  req.headers["Host"] = "example.com";
  req.headers["User-Agent"] = "TestAgent";
  req.headers["Accept"] = "*/*";
  req.headers["Connection"] = "close";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 200);
  EXPECT_TRUE(res->body.find("Host: example.com") != std::string::npos);
  EXPECT_TRUE(res->body.find("User-Agent: TestAgent") != std::string::npos);
  EXPECT_TRUE(res->body.find("Accept: */*") != std::string::npos);
  EXPECT_TRUE(res->body.find("Connection: close") != std::string::npos);
}

TEST_F(RequestHandlerTest, EchoPutMethod) {
  EchoHandler handler("/echo");
  HttpRequest req;
  req.method = "PUT";
  req.path = "/echo/resource";
  req.version = "HTTP/1.1";
  req.body = "update data";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 200);
  EXPECT_TRUE(res->body.find("PUT /echo/resource HTTP/1.1") !=
              std::string::npos);
  EXPECT_TRUE(res->body.find("update data") != std::string::npos);
}

TEST_F(RequestHandlerTest, EchoDeleteMethod) {
  EchoHandler handler("/echo");
  HttpRequest req;
  req.method = "DELETE";
  req.path = "/echo/item/123";
  req.version = "HTTP/1.1";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 200);
  EXPECT_TRUE(res->body.find("DELETE /echo/item/123 HTTP/1.1") !=
              std::string::npos);
}

// StaticHandler tests

TEST_F(RequestHandlerTest, StaticGetExistingFile) {
  StaticHandler handler("/static", temp_dir.string());
  HttpRequest req;
  req.method = "GET";
  req.path = "/static/test.txt";
  req.version = "HTTP/1.1";

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->headers["Content-Type"], "text/plain");
  EXPECT_EQ(res->body, "Hello, world!");
}

TEST_F(RequestHandlerTest, StaticGetMissingFile) {
  StaticHandler handler("/static", temp_dir.string());
  HttpRequest req;
  req.method = "GET";
  req.path = "/static/missing.txt";
  req.version = "HTTP/1.1";

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 404);
  EXPECT_EQ(res->body, "404 Not Found");
}

TEST_F(RequestHandlerTest, StaticNonGetMethods) {
  // Test that all non-GET methods return 405
  StaticHandler handler("/static", temp_dir.string());

  std::vector<std::string> methods = {"POST",  "PUT",  "DELETE",
                                      "PATCH", "HEAD", "OPTIONS"};

  for (const auto &method : methods) {
    HttpRequest req;
    req.method = method;
    req.path = "/static/test.txt";
    req.version = "HTTP/1.1";

    auto res = handler.handle_request(req);

    EXPECT_NE(res, nullptr) << "Failed for method " << method;
    EXPECT_EQ(res->status, 405) << "Wrong status for method " << method;
    EXPECT_EQ(res->body, "405 Method Not Allowed")
        << "Wrong body for method " << method;
  }
}

TEST_F(RequestHandlerTest, StaticDirectoryIndex) {
  StaticHandler handler("/static", temp_dir.string());
  HttpRequest req;
  req.method = "GET";
  req.path = "/static/";
  req.version = "HTTP/1.1";

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->headers["Content-Type"], "text/html");
  EXPECT_EQ(res->body, "<html><body>Index</body></html>");
}

TEST_F(RequestHandlerTest, StaticMimeTypes) {
  // Test multiple MIME types in a single test
  StaticHandler handler("/static", temp_dir.string());

  std::vector<std::tuple<std::string, std::string, std::string>> mime_tests = {
      {"image.jpg", "fake jpg", "image/jpeg"},
      {"image.jpeg", "fake jpeg", "image/jpeg"},
      {"image.png", "fake png", "image/png"},
      {"image.gif", "fake gif", "image/gif"},
      {"page.htm", "<html><body>Page</body></html>", "text/html"},
      {"page.html", "<html><body>Page</body></html>", "text/html"},
      {"file.txt", "text content", "text/plain"},
      {"archive.zip", "fake zip", "application/zip"}};

  for (const auto &[filename, content, expected_mime] : mime_tests) {
    std::ofstream file(temp_dir / filename);
    file << content;
    file.close();

    HttpRequest req;
    req.method = "GET";
    req.path = "/static/" + filename;
    req.version = "HTTP/1.1";

    auto res = handler.handle_request(req);

    EXPECT_NE(res, nullptr) << "Failed for " << filename;
    EXPECT_EQ(res->status, 200) << "Failed for " << filename;
    EXPECT_EQ(res->headers["Content-Type"], expected_mime)
        << "Wrong MIME type for " << filename;
  }
}

TEST_F(RequestHandlerTest, StaticUnknownExtension) {
  std::ofstream unknown(temp_dir / "file.xyz");
  unknown << "unknown content";
  unknown.close();

  StaticHandler handler("/static", temp_dir.string());
  HttpRequest req;
  req.method = "GET";
  req.path = "/static/file.xyz";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->headers["Content-Type"], "application/octet-stream");
}

TEST_F(RequestHandlerTest, StaticFileNoExtension) {
  std::ofstream noext(temp_dir / "README");
  noext << "readme content";
  noext.close();

  StaticHandler handler("/static", temp_dir.string());
  HttpRequest req;
  req.method = "GET";
  req.path = "/static/README";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->headers["Content-Type"], "application/octet-stream");
}