#include "echo_request_handler.h"

#include <sstream>

std::unique_ptr<HttpResponse>
EchoHandler::handle_request(const HttpRequest &req) {
  auto res = std::make_unique<HttpResponse>();
  std::stringstream ss;
  ss << req.method << " " << req.path << " " << req.version << "\r\n";

  if (!req.authenticated_user.empty()) {
    ss << "X-Authenticated-User: " << req.authenticated_user << "\r\n";
  }

  for (const auto &h : req.headers) {
    ss << h.first << ": " << h.second << "\r\n";
  }
  ss << "\r\n" << req.body;
  res->body = ss.str();
  res->headers["Content-Type"] = "text/plain";
  res->status = 200;
  return res;
}