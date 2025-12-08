#include "config_parser.h"
#include "config_utils.h"
#include "not_found_handler.h"
#include <gtest/gtest.h>
#include <sstream>

class ConfigUtilsTest : public ::testing::Test {
protected:
  NginxConfigParser parser_;
  NginxConfig config_;
};

// Tests for get_port()
TEST_F(ConfigUtilsTest, GetPortValid) {
  std::stringstream config_stream("listen 8080;");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  int port = get_port(config_);
  EXPECT_EQ(port, 8080);
}

TEST_F(ConfigUtilsTest, GetPortInServerBlock) {
  std::stringstream config_stream("server { listen 9000; }");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  int port = get_port(config_);
  EXPECT_EQ(port, 9000);
}

TEST_F(ConfigUtilsTest, GetPortNotFound) {
  std::stringstream config_stream("handler EchoHandler;");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  int port = get_port(config_);
  EXPECT_EQ(port, -1);
}

TEST_F(ConfigUtilsTest, GetPortInvalidFormat) {
  std::stringstream config_stream("listen abc;");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  int port = get_port(config_);
  EXPECT_EQ(port, -1);
}

TEST_F(ConfigUtilsTest, GetPortValidation) {
  // Test port validation with multiple cases
  struct PortTestCase {
    std::string config;
    int expected_port;
    std::string description;
  };

  std::vector<PortTestCase> test_cases = {
      {"listen 0;", -1, "Port 0 (too low)"},
      {"listen -1;", -1, "Negative port"},
      {"listen 65536;", -1, "Port 65536 (too high)"},
      {"listen 1;", 1, "Port 1 (minimum valid)"},
      {"listen 65535;", 65535, "Port 65535 (maximum valid)"},
      {"listen 8080;", 8080, "Port 8080 (typical valid)"}};

  for (const auto &test_case : test_cases) {
    NginxConfig config;
    std::stringstream config_stream(test_case.config);
    ASSERT_TRUE(parser_.Parse(&config_stream, &config))
        << "Failed to parse: " << test_case.description;

    int port = get_port(config);
    EXPECT_EQ(port, test_case.expected_port) << test_case.description;
  }
}

// Tests for get_server_block()
TEST_F(ConfigUtilsTest, GetServerBlockTopLevel) {
  std::stringstream config_stream("listen 8080;");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  const NginxConfig *server_config = get_server_block(config_);
  EXPECT_EQ(server_config, &config_);
}

TEST_F(ConfigUtilsTest, GetServerBlockWithServerDirective) {
  std::stringstream config_stream("server { listen 9000; }");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  const NginxConfig *server_config = get_server_block(config_);
  EXPECT_NE(server_config, &config_);
  EXPECT_NE(server_config, nullptr);
}

TEST_F(ConfigUtilsTest, GetServerBlockEmpty) {
  std::stringstream config_stream("");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  const NginxConfig *server_config = get_server_block(config_);
  EXPECT_EQ(server_config, &config_);
}

// Tests for parse_config()
TEST_F(ConfigUtilsTest, ParseConfigWithPortAndEcho) {
  std::stringstream config_stream(R"(
        server {
            listen 8080;
            location /echo {
                handler EchoHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 8080);
  EXPECT_EQ(sc.handlers.size(), 1);
  EXPECT_NE(sc.handlers["/echo"], nullptr);
}

TEST_F(ConfigUtilsTest, ParseConfigWithStatic) {
  std::stringstream config_stream(R"(
        server {
            listen 9000;
            location /static {
                handler StaticHandler;
                root /tmp/files;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 9000);
  EXPECT_EQ(sc.handlers.size(), 1);
  EXPECT_NE(sc.handlers["/static"], nullptr);
}

TEST_F(ConfigUtilsTest, ParseConfigMultipleHandlers) {
  std::stringstream config_stream(R"(
        server {
            listen 8080;
            location /echo {
                handler EchoHandler;
            }
            location /static {
                handler StaticHandler;
                root /tmp/files;
            }
            location /api {
                handler EchoHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 8080);
  EXPECT_EQ(sc.handlers.size(), 3);
  EXPECT_NE(sc.handlers["/echo"], nullptr);
  EXPECT_NE(sc.handlers["/static"], nullptr);
  EXPECT_NE(sc.handlers["/api"], nullptr);
}

TEST_F(ConfigUtilsTest, ParseConfigNoPort) {
  std::stringstream config_stream(R"(
        server {
            location /echo {
                handler EchoHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, -1);
  EXPECT_EQ(sc.handlers.size(), 1);
}

TEST_F(ConfigUtilsTest, ParseConfigInvalidPortInConfig) {
  std::stringstream config_stream(R"(
        server {
            listen invalid;
            location /echo {
                handler EchoHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, -1);
}

TEST_F(ConfigUtilsTest, ParseConfigPortOutOfRange) {
  std::stringstream config_stream(R"(
        server {
            listen 70000;
            location /echo {
                handler EchoHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, -1);
}

TEST_F(ConfigUtilsTest, ParseConfigStaticWithoutRoot) {
  std::stringstream config_stream(R"(
        server {
            listen 8080;
            location /static {
                handler StaticHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 8080);
  // Handler should not be created without root
  EXPECT_EQ(sc.handlers.size(), 0);
}

TEST_F(ConfigUtilsTest, ParseConfigUnknownHandlerType) {
  std::stringstream config_stream(R"(
        server {
            listen 8080;
            location /unknown {
                handler UnknownHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 8080);
  // Unknown type should be ignored
  EXPECT_EQ(sc.handlers.size(), 0);
}

TEST_F(ConfigUtilsTest, ParseConfigNoHandlers) {
  std::stringstream config_stream("server { listen 8080; }");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 8080);
  EXPECT_EQ(sc.handlers.size(), 0);
}

TEST_F(ConfigUtilsTest, ParseConfigRootHandler) {
  std::stringstream config_stream(R"(
        server {
            listen 8080;
            location / {
                handler EchoHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 8080);
  EXPECT_EQ(sc.handlers.size(), 1);
  EXPECT_NE(sc.handlers["/"], nullptr);
}

TEST_F(ConfigUtilsTest, ParseConfigNestedPaths) {
  std::stringstream config_stream(R"(
        server {
            listen 8080;
            location /api/v1 {
                handler EchoHandler;
            }
            location /api/v2 {
                handler EchoHandler;
            }
        }
    )");
  ASSERT_TRUE(parser_.Parse(&config_stream, &config_));
  ServerConfig sc = parse_config(config_);
  EXPECT_EQ(sc.port, 8080);
  EXPECT_EQ(sc.handlers.size(), 2);
  EXPECT_NE(sc.handlers["/api/v1"], nullptr);
  EXPECT_NE(sc.handlers["/api/v2"], nullptr);
}
