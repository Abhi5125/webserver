#ifndef SERVER_H_
#define SERVER_H_

#include "auth_manager.h"
#include "config_utils.h" // For ServerConfig
#include "request_handler.h"
#include <boost/asio.hpp>
#include <map>
#include <memory>

using tcp = boost::asio::ip::tcp;

class session;

class server {
public:
  server(boost::asio::io_service &io_service, const ServerConfig &config);

  tcp::acceptor &get_acceptor() { return acceptor_; }

private:
  void start_accept();
  void handle_accept(std::shared_ptr<session> new_session,
                     const boost::system::error_code &error);

  boost::asio::io_service &io_service_;
  tcp::acceptor acceptor_;
  std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers_;
  std::shared_ptr<AuthManager> auth_manager_;
};

#endif // SERVER_H_