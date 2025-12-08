#include "auth_manager.h"
#include "gtest/gtest.h"
#include <string>
#include <unordered_map>
#include <unordered_set>

class AuthManagerTest : public ::testing::Test {
protected:
  void SetUp() override {
    std::unordered_set<std::string> protected_paths = {"/protected"};
    // user: "user", password: "password"
    // sha256("password") =
    // "5e884898da28047151d0e56f8dc6292773603d0d6aabbdd62a11ef721d1542d8"
    std::unordered_map<std::string, std::string> users = {
        {"user",
         "5e884898da28047151d0e56f8dc6292773603d0d6aabbdd62a11ef721d1542d8"}};
    auth_manager_ = std::make_unique<AuthManager>(protected_paths, users);
  }

  std::unique_ptr<AuthManager> auth_manager_;
};

TEST_F(AuthManagerTest, UnprotectedPath) {
  HttpRequest req;
  req.path = "/public";
  std::string username;
  EXPECT_TRUE(auth_manager_->validate_request(req, username));
  EXPECT_TRUE(username.empty());
}

TEST_F(AuthManagerTest, ProtectedPathNoHeader) {
  HttpRequest req;
  req.path = "/protected/resource";
  std::string username;
  EXPECT_FALSE(auth_manager_->validate_request(req, username));
}

TEST_F(AuthManagerTest, ProtectedPathWrongHeaderFormat) {
  HttpRequest req;
  req.path = "/protected";
  req.headers["Authorization"] = "Bearer token";
  std::string username;
  EXPECT_FALSE(auth_manager_->validate_request(req, username));
}

TEST_F(AuthManagerTest, ProtectedPathWrongCredentials) {
  HttpRequest req;
  req.path = "/protected";
  // user:wrong -> base64
  req.headers["Authorization"] = "Basic dXNlcjp3cm9uZw==";
  std::string username;
  EXPECT_FALSE(auth_manager_->validate_request(req, username));
}

TEST_F(AuthManagerTest, ProtectedPathCorrectCredentials) {
  HttpRequest req;
  req.path = "/protected";
  // user:password -> base64 -> dXNlcjpwYXNzd29yZA==
  req.headers["Authorization"] = "Basic dXNlcjpwYXNzd29yZA==";
  std::string username;
  EXPECT_TRUE(auth_manager_->validate_request(req, username));
  EXPECT_EQ(username, "user");
}

TEST_F(AuthManagerTest, ProtectedPathCorrectCredentialsPrefix) {
  HttpRequest req;
  req.path = "/protected/deep/resource";
  // user:password -> base64 -> dXNlcjpwYXNzd29yZA==
  req.headers["Authorization"] = "Basic dXNlcjpwYXNzd29yZA==";
  std::string username;
  EXPECT_TRUE(auth_manager_->validate_request(req, username));
  EXPECT_EQ(username, "user");
}

TEST_F(AuthManagerTest, ValidSessionCookie) {
  std::string token = "some_valid_session_token";
  std::string user = "test@ucla.edu";
  auth_manager_->add_session(token, user);

  HttpRequest req;
  req.path = "/protected/resource";
  req.headers["Cookie"] = "session_id=" + token;

  std::string username;
  EXPECT_TRUE(auth_manager_->validate_request(req, username));
  EXPECT_EQ(username, user);
}
