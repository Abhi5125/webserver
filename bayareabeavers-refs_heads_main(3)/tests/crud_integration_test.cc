#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <filesystem>
#include <gtest/gtest.h>
#include <thread>

#include "../include/config_utils.h" // For ServerConfig
#include "../include/crud_handler.h"
#include "../include/request_handler.h"
#include "../include/server.h"

namespace beast = boost::beast;
namespace http = beast::http;
namespace fs = std::filesystem;

using tcp = boost::asio::ip::tcp;

class CrudIntegrationTest : public ::testing::Test {
protected:
  void SetUp() override {
    // ───────────────────────────────────────────────
    // Create temporary storage directory
    // ───────────────────────────────────────────────
    char templ[] = "/tmp/crud_test_XXXXXX";
    char *d = mkdtemp(templ);
    ASSERT_NE(d, nullptr);
    data_path_ = fs::path(d);

    // ───────────────────────────────────────────────
    // Build factory map
    // ───────────────────────────────────────────────
    factories_["/api/"] =
        std::make_shared<CrudHandlerFactory>("/api/", data_path_.string());

    // ───────────────────────────────────────────────
    // Setup IO + server
    // ───────────────────────────────────────────────
    io_service_ = std::make_unique<boost::asio::io_service>();
    port_ = 8085; // fixed port for integration test

    ServerConfig config;
    config.port = port_;
    config.handlers = factories_;

    server_instance_ = std::make_unique<server>(*io_service_, config);

    // Run server event loop
    server_thread_ = std::thread([this]() { io_service_->run(); });
  }

  void TearDown() override {
    io_service_->stop();
    if (server_thread_.joinable())
      server_thread_.join();

    fs::remove_all(data_path_);
  }

  // ───────────────────────────────────────────────
  // Helper: send HTTP request to the server
  // ───────────────────────────────────────────────
  std::string send_request(const std::string &method, const std::string &uri,
                           const std::string &body = "") {
    boost::asio::io_context ioc;
    tcp::socket socket(ioc);

    socket.connect({tcp::v4(), static_cast<unsigned short>(port_)});

    http::request<http::string_body> req{http::string_to_verb(method), uri, 11};
    req.set(http::field::host, "localhost");

    if (!body.empty()) {
      req.body() = body;
      req.set(http::field::content_type, "application/json");
      req.prepare_payload();
    }

    http::write(socket, req);

    beast::flat_buffer buffer;
    http::response<http::string_body> res;
    http::read(socket, buffer, res);

    return res.body();
  }

  // ───────────────────────────────────────────────
  // Safe id extraction (won’t cause compile error)
  // ───────────────────────────────────────────────
  int extract_id(const std::string &body) {
    auto pos = body.find("\"id\":");
    if (pos == std::string::npos) {
      ADD_FAILURE() << "Did not find id field in response: " << body;
      return -1;
    }
    auto start = body.find_first_of("0123456789", pos);
    return std::stoi(body.substr(start));
  }

  // Fields
  fs::path data_path_;
  std::unique_ptr<boost::asio::io_service> io_service_;
  std::unique_ptr<server> server_instance_;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> factories_;
  std::thread server_thread_;
  short port_;
};

// ───────────────────────────────────────────────
// Actual CRUD integration test
// ───────────────────────────────────────────────

TEST_F(CrudIntegrationTest, CreateRetrieveDelete) {
  const std::string entity = "Shoes";
  const std::string json = R"({"brand":"Nike","size":11})";

  // CREATE
  std::string resp = send_request("POST", "/api/" + entity, json);
  int id = extract_id(resp);
  ASSERT_GT(id, 0);

  // RETRIEVE
  resp = send_request("GET", "/api/" + entity + "/" + std::to_string(id));
  ASSERT_EQ(resp, json);

  // DELETE
  resp = send_request("DELETE", "/api/" + entity + "/" + std::to_string(id));
  ASSERT_TRUE(resp.find("Deleted") != std::string::npos);

  // VERIFY GONE
  resp = send_request("GET", "/api/" + entity + "/" + std::to_string(id));
  ASSERT_TRUE(resp.find("ID does not exist") != std::string::npos);
}
