#ifndef USER_INFO_HANDLER_H_
#define USER_INFO_HANDLER_H_

#include "request_handler.h"
#include <string>

class UserInfoHandler : public RequestHandler {
public:
  UserInfoHandler(const std::string &prefix) : RequestHandler(prefix) {}

  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &req) override;
};

class UserInfoHandlerFactory : public RequestHandlerFactory {
public:
  UserInfoHandlerFactory(std::string prefix) : prefix_(std::move(prefix)) {}

  std::unique_ptr<RequestHandler> create() override {
    return std::make_unique<UserInfoHandler>(prefix_);
  }

private:
  std::string prefix_;
};

#endif // USER_INFO_HANDLER_H_