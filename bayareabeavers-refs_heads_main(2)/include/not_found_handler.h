#ifndef NOT_FOUND_HANDLER_H_
#define NOT_FOUND_HANDLER_H_

#include "request_handler.h"

class NotFoundHandler : public RequestHandler {
public:
  NotFoundHandler(const std::string &prefix) : RequestHandler(prefix) {}
  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &) override {
    auto res = std::make_unique<HttpResponse>();
    res->status = 404;
    res->headers["Content-Type"] = "text/plain";
    res->body = "404 Not Found";
    return res;
  }
};

#endif // NOT_FOUND_HANDLER_H_