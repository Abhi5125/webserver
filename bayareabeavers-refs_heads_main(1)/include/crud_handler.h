#ifndef CRUD_HANDLER_H
#define CRUD_HANDLER_H

#include "config_parser.h"
#include "request_handler.h"
#include <boost/beast/http.hpp>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace http = boost::beast::http;

// Represents a single CRUD API request handler
class CrudHandler : public RequestHandler {
public:
  CrudHandler(const std::string &location_path, const std::string &data_path);

  // Handles the incoming HTTP request
  std::unique_ptr<HttpResponse> handle_request(const HttpRequest &req) override;

private:
  // Helper to create a response
  std::unique_ptr<HttpResponse>
  create_response(http::status status, const std::string &body = "",
                  const std::string &content_type = "application/json");

  // CRUD operation handlers
  std::unique_ptr<HttpResponse> handle_create(const HttpRequest &req,
                                              const std::string &entity);
  std::unique_ptr<HttpResponse> handle_retrieve(const HttpRequest &req,
                                                const std::string &entity,
                                                const std::string &id);
  std::unique_ptr<HttpResponse> handle_update(const HttpRequest &req,
                                              const std::string &entity,
                                              const std::string &id);
  std::unique_ptr<HttpResponse> handle_delete(const HttpRequest &req,
                                              const std::string &entity,
                                              const std::string &id);
  std::unique_ptr<HttpResponse> handle_list(const HttpRequest &req,
                                            const std::string &entity);

  // Utility to parse the request path into entity and id
  // Returns true if the path is valid for a CRUD operation
  bool parse_path(const std::string &path, std::string &entity,
                  std::string &id);

  // Finds the next available ID for a new entity
  int get_next_id(const std::string &entity_path);

  std::string location_path_;
  std::string data_path_;
};

// Factory for creating CrudHandler instances
class CrudHandlerFactory : public RequestHandlerFactory {
public:
  CrudHandlerFactory(std::string location_path, std::string data_path)
      : location_path_(std::move(location_path)),
        data_path_(std::move(data_path)) {}

  // Creates a new CrudHandler
  std::unique_ptr<RequestHandler> create() override {
    return std::make_unique<CrudHandler>(location_path_, data_path_);
  }

private:
  std::string location_path_;
  std::string data_path_;
};

#endif // CRUD_HANDLER_H
