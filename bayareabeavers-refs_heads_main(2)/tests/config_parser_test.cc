#include "config_parser.h"
#include "gtest/gtest.h"
#include <cstdio>
#include <fstream>
#include <sstream>

// Test fixture for NginxConfigParser tests
class NginxConfigParserTest : public ::testing::Test {
protected:
  NginxConfigParser parser_;
  NginxConfig config_;
};

// Test a simple valid config with port
TEST_F(NginxConfigParserTest, SimplePortConfig) {
  std::stringstream config_stream("port 8080;");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ASSERT_EQ(config_.statements_.size(), 1);
  EXPECT_EQ(config_.statements_[0]->tokens_.size(), 2);
  EXPECT_EQ(config_.statements_[0]->tokens_[0], "port");
  EXPECT_EQ(config_.statements_[0]->tokens_[1], "8080");
}

// Test config with comments related to port
TEST_F(NginxConfigParserTest, CommentPortConfig) {
  std::stringstream config_stream(
      "# this is a comment\nport 8080; # another comment");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ASSERT_EQ(config_.statements_.size(), 1);
  EXPECT_EQ(config_.statements_[0]->tokens_.size(), 2);
  EXPECT_EQ(config_.statements_[0]->tokens_[0], "port");
  EXPECT_EQ(config_.statements_[0]->tokens_[1], "8080");
}

// Test invalid configs
TEST_F(NginxConfigParserTest, InvalidConfigUnmatchedBrace) {
  std::stringstream config_stream("server { port 8080;");
  EXPECT_FALSE(parser_.Parse(&config_stream, &config_));
}

TEST_F(NginxConfigParserTest, InvalidConfigUnexpectedToken) {
  std::stringstream config_stream("port 8080 extra"); // missing semicolon
  EXPECT_FALSE(parser_.Parse(&config_stream, &config_));
}

TEST_F(NginxConfigParserTest, InvalidConfigMissingSemicolon) {
  std::stringstream config_stream("port 8080");
  EXPECT_FALSE(parser_.Parse(&config_stream, &config_));
}

TEST_F(NginxConfigParserTest, EmptyConfig) {
  std::stringstream config_stream("");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  EXPECT_EQ(config_.statements_.size(), 0);
}

TEST_F(NginxConfigParserTest, MultiplePortStatements) {
  std::stringstream config_stream("port 8080; port 9090;");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ASSERT_EQ(config_.statements_.size(), 2);
  EXPECT_EQ(config_.statements_[0]->tokens_[0], "port");
  EXPECT_EQ(config_.statements_[0]->tokens_[1], "8080");
  EXPECT_EQ(config_.statements_[1]->tokens_[0], "port");
  EXPECT_EQ(config_.statements_[1]->tokens_[1], "9090");
}

// Test ToString method for a simple port config
TEST(NginxConfigToStringTest, SimplePortToString) {
  NginxConfig config;
  auto statement = std::make_shared<NginxConfigStatement>();
  statement->tokens_.push_back("port");
  statement->tokens_.push_back("8080");
  config.statements_.push_back(statement);
  EXPECT_EQ(config.ToString(0), "port 8080;\n");
}

TEST_F(NginxConfigParserTest, ParseFromFile) {
  const char *filename = "test_config_file";
  std::ofstream config_file(filename);
  config_file << "port 8080;";
  config_file.close();

  ASSERT_TRUE(parser_.Parse(filename, &config_));
  ASSERT_EQ(config_.statements_.size(), 1);
  EXPECT_EQ(config_.statements_[0]->tokens_.size(), 2);
  EXPECT_EQ(config_.statements_[0]->tokens_[0], "port");
  EXPECT_EQ(config_.statements_[0]->tokens_[1], "8080");

  remove(filename);
}

TEST_F(NginxConfigParserTest, ParseFromFileFails) {
  EXPECT_FALSE(parser_.Parse("non_existent_file", &config_));
}

TEST_F(NginxConfigParserTest, NullConfig) {
  std::stringstream config_stream("port 8080;");
  EXPECT_FALSE(parser_.Parse(&config_stream, nullptr));
}

// Tests that server block listen overrides top-level listen.
TEST_F(NginxConfigParserTest, ListenPrecedenceServerBlockWins) {
  std::stringstream config_stream(R"(
    listen 8080;
    server {
      listen 9000;
    }
  )");

  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ASSERT_EQ(config_.statements_.size(), 2);

  EXPECT_EQ(config_.statements_[0]->tokens_[0], "listen");
  EXPECT_EQ(config_.statements_[0]->tokens_[1], "8080");

  const NginxConfig *server_block = config_.statements_[1]->child_block_.get();
  ASSERT_NE(server_block, nullptr);
  EXPECT_EQ(server_block->statements_[0]->tokens_[0], "listen");
  EXPECT_EQ(server_block->statements_[0]->tokens_[1], "9000");
}

// Tests parsing of non-numeric listen value.
TEST_F(NginxConfigParserTest, InvalidNonIntegerListenToken) {
  std::stringstream config_stream("listen abc;");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ASSERT_EQ(config_.statements_.size(), 1);
  EXPECT_EQ(config_.statements_[0]->tokens_[0], "listen");
  EXPECT_EQ(config_.statements_[0]->tokens_[1], "abc");
}