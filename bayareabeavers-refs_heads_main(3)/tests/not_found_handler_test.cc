#include "not_found_handler.h"
#include <gtest/gtest.h>

// Test that NotFoundHandler returns 404 status
TEST(NotFoundHandlerTest, Returns404Status) {
  NotFoundHandler handler("/");
  HttpRequest req;
  req.method = "GET";
  req.path = "/nonexistent";
  req.version = "HTTP/1.1";

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 404);
}

// Test that NotFoundHandler returns correct content type
TEST(NotFoundHandlerTest, ReturnsCorrectContentType) {
  NotFoundHandler handler("/");
  HttpRequest req;
  req.method = "GET";
  req.path = "/missing";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->headers["Content-Type"], "text/plain");
}

// Test that NotFoundHandler returns correct body
TEST(NotFoundHandlerTest, ReturnsNotFoundMessage) {
  NotFoundHandler handler("/");
  HttpRequest req;
  req.method = "GET";
  req.path = "/does-not-exist";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->body, "404 Not Found");
}

// Test NotFoundHandler with POST method
TEST(NotFoundHandlerTest, HandlesPostMethod) {
  NotFoundHandler handler("/");
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/missing";
  req.body = "some data";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 404);
  EXPECT_EQ(res->body, "404 Not Found");
}

// Test NotFoundHandler with PUT method
TEST(NotFoundHandlerTest, HandlesPutMethod) {
  NotFoundHandler handler("/");
  HttpRequest req;
  req.method = "PUT";
  req.path = "/update/nonexistent";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 404);
}

// Test NotFoundHandler with DELETE method
TEST(NotFoundHandlerTest, HandlesDeleteMethod) {
  NotFoundHandler handler("/");
  HttpRequest req;
  req.method = "DELETE";
  req.path = "/delete/missing";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 404);
}

// Test NotFoundHandler with different prefixes
TEST(NotFoundHandlerTest, WorksWithDifferentPrefixes) {
  NotFoundHandler handler1("/");
  NotFoundHandler handler2("/api");
  NotFoundHandler handler3("/static");

  HttpRequest req;
  req.method = "GET";
  req.path = "/test";

  auto res1 = handler1.handle_request(req);
  auto res2 = handler2.handle_request(req);
  auto res3 = handler3.handle_request(req);

  EXPECT_EQ(res1->status, 404);
  EXPECT_EQ(res2->status, 404);
  EXPECT_EQ(res3->status, 404);
}

// Test NotFoundHandler with empty request
TEST(NotFoundHandlerTest, HandlesEmptyRequest) {
  NotFoundHandler handler("/");
  HttpRequest req;

  auto res = handler.handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 404);
  EXPECT_EQ(res->body, "404 Not Found");
}

// Test NotFoundHandler with headers
TEST(NotFoundHandlerTest, HandlesRequestWithHeaders) {
  NotFoundHandler handler("/");
  HttpRequest req;
  req.method = "GET";
  req.path = "/missing";
  req.headers["Host"] = "localhost:8080";
  req.headers["User-Agent"] = "Test";

  auto res = handler.handle_request(req);

  EXPECT_EQ(res->status, 404);
  EXPECT_EQ(res->headers["Content-Type"], "text/plain");
}

// Test that NotFoundHandler always returns same response for any path
TEST(NotFoundHandlerTest, ConsistentResponseForAllPaths) {
  NotFoundHandler handler("/");

  std::vector<std::string> paths = {
      "/",
      "/foo",
      "/foo/bar",
      "/api/v1/resource",
      "/static/file.html",
      "/very/long/nested/path/that/does/not/exist"};

  for (const auto &path : paths) {
    HttpRequest req;
    req.method = "GET";
    req.path = path;

    auto res = handler.handle_request(req);

    EXPECT_EQ(res->status, 404) << "Failed for path: " << path;
    EXPECT_EQ(res->body, "404 Not Found") << "Failed for path: " << path;
  }
}
