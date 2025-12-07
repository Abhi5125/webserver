#include "server.h"
#include "session.h"
#include <boost/bind/bind.hpp>

server::server(
    boost::asio::io_service &io_service, short port,
    std::map<std::string, std::shared_ptr<RequestHandlerFactory>> handlers)
    : io_service_(io_service),
      acceptor_(io_service, tcp::endpoint(tcp::v4(), port)),
      handlers_(std::move(handlers)) {
  start_accept();
}

void server::start_accept() {
  // Create a new session using shared_ptr for automatic memory management
  auto new_session = std::make_shared<session>(io_service_, handlers_);
  acceptor_.async_accept(new_session->socket(),
                         boost::bind(&server::handle_accept, this, new_session,
                                     boost::asio::placeholders::error));
}

void server::handle_accept(std::shared_ptr<session> new_session,
                           const boost::system::error_code &error) {
  if (!error) {
    new_session->start(); // Start handling the new connection
  }
  // If error, new_session will be automatically cleaned up by shared_ptr
  // Immediately start accepting the next connection (async loop pattern)
  start_accept();
}