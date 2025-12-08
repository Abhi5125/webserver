#ifndef SESSION_H_
#define SESSION_H_

#include "auth_manager.h"
#include "logger.h"
#include "request_handler.h"
#include <boost/asio.hpp>
#include <boost/bind/bind.hpp>
#include <map>
#include <memory>

using tcp = boost::asio::ip::tcp;

// Use enable_shared_from_this to allow the session to safely extend its own
// lifetime during async operations without manual memory management
class session : public std::enable_shared_from_this<session> {
public:
  session(boost::asio::io_service &io_service,
          const std::map<std::string, std::shared_ptr<RequestHandlerFactory>>
              &handlers,
          std::shared_ptr<AuthManager> auth_manager);
  tcp::socket &socket();
  void start();

private:
  void handle_read(const boost::system::error_code &error,
                   size_t bytes_transferred);
  void handle_body_read(const boost::system::error_code &error,
                        size_t bytes_transferred);
  void process_request();
  void handle_write(const boost::system::error_code &error);

  std::string get_remote_endpoint_info();
  void send_error_response(int status_code, const std::string &message);
  std::shared_ptr<RequestHandlerFactory>
  select_handler(const std::string &path);
  std::string serialize_response(const HttpResponse &resp);

  tcp::socket socket_;
  boost::asio::streambuf request_buf_;
  boost::asio::streambuf body_buf_;
  std::string response_;
  HttpRequest req_;
  const std::map<std::string, std::shared_ptr<RequestHandlerFactory>>
      &handlers_;
  std::shared_ptr<AuthManager> auth_manager_;

  friend class TestableSession;
};

bool parse_http_request(const std::string &raw_headers, HttpRequest *req);

#endif // SESSION_H_
