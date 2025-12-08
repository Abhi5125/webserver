#ifndef SLEEP_REQUEST_HANDLER_H_
#define SLEEP_REQUEST_HANDLER_H_

#include "request_handler.h"
#include <memory>

class SleepHandler : public RequestHandler {
public:
  SleepHandler(const std::string &prefix) : RequestHandler(prefix) {}

  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &req) override;
};

#endif // SLEEP_REQUEST_HANDLER_H_
