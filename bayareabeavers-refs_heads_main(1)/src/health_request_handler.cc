#include "health_request_handler.h"

HealthRequestHandler::HealthRequestHandler(const std::string &prefix)
    : RequestHandler(prefix) {}

std::unique_ptr<HttpResponse>
HealthRequestHandler::handle_request(const HttpRequest &req) {
  auto res = std::make_unique<HttpResponse>();
  res->status = 200;
  res->headers["Content-Type"] = "text/plain";
  res->body = "OK";
  return res;
}
