#ifndef HEALTH_REQUEST_HANDLER_H
#define HEALTH_REQUEST_HANDLER_H

#include "request_handler.h"

// This handler provides a /health check that always returns OK to show the
// server is running

class HealthRequestHandler : public RequestHandler {
public:
  explicit HealthRequestHandler(const std::string &prefix);

  std::unique_ptr<HttpResponse>
  handle_request(const HttpRequest &req) override;
};

#endif // HEALTH_REQUEST_HANDLER_H
