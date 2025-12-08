#ifndef REQUEST_HANDLER_H_
#define REQUEST_HANDLER_H_

#include <map>
#include <memory>
#include <string>

struct HttpRequest {
  std::string method;
  std::string path;
  std::string version;
  std::map<std::string, std::string> headers;
  std::string body;

  std::string authenticated_user;
};

struct HttpResponse {
  int status = 200;
  std::map<std::string, std::string> headers;
  std::string body;
};

class RequestHandler {
public:
  RequestHandler(const std::string &prefix) : prefix_(prefix) {}
  virtual ~RequestHandler() = default;

  // Common API interface: handler allocates and returns the response
  virtual std::unique_ptr<HttpResponse>
  handle_request(const HttpRequest &req) = 0;

protected:
  std::string prefix_;
};

// Factory interface for creating RequestHandlers
class RequestHandlerFactory {
public:
  virtual ~RequestHandlerFactory() = default;
  virtual std::unique_ptr<RequestHandler> create() = 0;
};

template <typename T> class SimpleFactory : public RequestHandlerFactory {
public:
  explicit SimpleFactory(std::string prefix) : prefix_(std::move(prefix)) {}
  std::unique_ptr<RequestHandler> create() override {
    return std::make_unique<T>(prefix_);
  }

private:
  std::string prefix_;
};

#endif // REQUEST_HANDLER_H_