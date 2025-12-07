#ifndef ECHO_REQUEST_HANDLER_H_
#define ECHO_REQUEST_HANDLER_H_

#include "request_handler.h"

class EchoHandler : public RequestHandler {
public:
  EchoHandler(const std::string &prefix) : RequestHandler(prefix) {}
  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &req) override;
};

class EchoHandlerFactory : public RequestHandlerFactory {
public:
  EchoHandlerFactory(std::string prefix) : prefix_(std::move(prefix)) {}
  std::unique_ptr<RequestHandler> create() override {
    return std::make_unique<EchoHandler>(prefix_);
  }

private:
  std::string prefix_;
};

#endif // ECHO_REQUEST_HANDLER_H_