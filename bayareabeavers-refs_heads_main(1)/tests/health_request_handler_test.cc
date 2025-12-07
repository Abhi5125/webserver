#include "health_request_handler.h"
#include "gtest/gtest.h"

class HealthRequestHandlerTest : public ::testing::Test {
protected:
  void SetUp() override { handler_ = std::make_unique<HealthRequestHandler>("/health"); }
  std::unique_ptr<HealthRequestHandler> handler_;
};

TEST_F(HealthRequestHandlerTest, ReturnsOk) {
  HttpRequest req;
  req.method = "GET";
  req.path = "/health";

  auto resp = handler_->handle_request(req);
  ASSERT_NE(resp, nullptr);
  EXPECT_EQ(resp->status, 200);
  EXPECT_EQ(resp->body, "OK");
  EXPECT_EQ(resp->headers["Content-Type"], "text/plain");
}

TEST_F(HealthRequestHandlerTest, ReturnsOkForAnyMethod) {
    HttpRequest req;
    req.method = "POST";
    req.path = "/health";

    auto resp = handler_->handle_request(req);
    ASSERT_NE(resp, nullptr);
    EXPECT_EQ(resp->status, 200);
    EXPECT_EQ(resp->body, "OK");
}
