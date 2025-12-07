#ifndef STATIC_REQUEST_HANDLER_H_
#define STATIC_REQUEST_HANDLER_H_

#include "request_handler.h"
#include <map>
#include <string>

class StaticHandler : public RequestHandler {
public:
  StaticHandler(const std::string &prefix, const std::string &root)
      : RequestHandler(prefix), root_(root) {}
  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &req) override;

private:
  std::string root_;
  std::map<std::string, std::string> mime_types_ = {
      {".html", "text/html"}, {".htm", "text/html"},
      {".jpg", "image/jpeg"}, {".jpeg", "image/jpeg"},
      {".png", "image/png"},  {".gif", "image/gif"},
      {".txt", "text/plain"}, {".zip", "application/zip"}};
};

class StaticHandlerFactory : public RequestHandlerFactory {
public:
  StaticHandlerFactory(std::string prefix, std::string root)
      : prefix_(std::move(prefix)), root_(std::move(root)) {}
  std::unique_ptr<RequestHandler> create() override {
    return std::make_unique<StaticHandler>(prefix_, root_);
  }

private:
  std::string prefix_;
  std::string root_;
};

#endif // STATIC_REQUEST_HANDLER_H_