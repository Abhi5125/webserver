#include "static_request_handler.h"

#include "logger.h"
#include <fstream>
#include <sstream>

std::unique_ptr<HttpResponse>
StaticHandler::handle_request(const HttpRequest &req) {
  auto res = std::make_unique<HttpResponse>();

  if (!req.authenticated_user.empty()) {
    BOOST_LOG_TRIVIAL(debug)
        << "Serving static file to user: " << req.authenticated_user;
  }

  if (req.method != "GET") {
    res->status = 405;
    res->headers["Content-Type"] = "text/plain";
    res->body = "405 Method Not Allowed";
    BOOST_LOG_TRIVIAL(error)
        << "Method not allowed: " << req.method << " for path: " << req.path;
    return res;
  }

  std::string rel_path = req.path.substr(prefix_.length());
  std::string full_path = root_ + rel_path;

  // If path ends with '/', attempt to serve index.html
  if (!rel_path.empty() && rel_path.back() == '/') {
    full_path += "index.html";
  }

  std::ifstream file(full_path, std::ios::binary);
  if (!file) {
    res->status = 404;
    res->headers["Content-Type"] = "text/plain";
    res->body = "404 Not Found";
    BOOST_LOG_TRIVIAL(info) << "File not found: " << full_path;
    return res;
  }

  // Read entire file into response body
  std::stringstream buffer;
  buffer << file.rdbuf();
  res->body = buffer.str();

  // Determine MIME type based on file extension
  std::string ext;
  size_t dot_pos = full_path.rfind('.');
  if (dot_pos != std::string::npos) {
    ext = full_path.substr(dot_pos);
  }
  auto mime_it = mime_types_.find(ext);
  res->headers["Content-Type"] = (mime_it != mime_types_.end())
                                     ? mime_it->second
                                     : "application/octet-stream";

  res->status = 200;
  BOOST_LOG_TRIVIAL(info) << "Serving static file: " << full_path;
  return res;
}
