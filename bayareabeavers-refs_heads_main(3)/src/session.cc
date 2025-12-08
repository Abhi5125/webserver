#include "session.h"
#include "not_found_handler.h"

// -----------------------------------------------------------------------------
// session.cc
// One connection = one `session`.
// Owns a TCP socket, reads an HTTP/1.1 request, builds an HttpRequest,
// dispatches to a RequestHandler (based on longest path prefix), writes
// response, then closes the connection (no keep-alive).
//
// Parsing model:
//   1) async_read_some() to accumulate bytes into `request_buf_`
//   2) find end-of-headers marker "\r\n\r\n"
//   3) parse request-line + headers (no chunked encoding; Content-Length only)
//   4) if body expected and not fully buffered, async_read() the remaining
//   bytes
//   5) route + handle -> HttpResponse -> async_write() -> shutdown(close)
//
// Notes:
//   - Header names are treated as case-sensitive here for simplicity.
//   - URL-decoding is applied to the path; malformed % encodings yield 400.
//   - Longest-prefix match chooses which RequestHandler handles the request.
//   - We always send Content-Length and close afterwards.
// -----------------------------------------------------------------------------
#include <iostream>
#include <ostream>
#include <sstream>
#include <string>

session::session(
    boost::asio::io_service &io_service,
    const std::map<std::string, std::shared_ptr<RequestHandlerFactory>>
        &handlers,
    std::shared_ptr<AuthManager> auth_manager)
    : socket_(io_service), handlers_(handlers), auth_manager_(auth_manager) {}

tcp::socket &session::socket() { return socket_; }

std::string session::get_remote_endpoint_info() {
  try {
    auto endpoint = socket_.remote_endpoint();
    return endpoint.address().to_string() + ":" +
           std::to_string(endpoint.port());
  } catch (const boost::system::system_error &e) {
    // Only log at debug/trace level if available, otherwise just warning or
    // ignore to match prev behavior mostly
    return "unknown";
  }
}

void session::send_error_response(int status_code, const std::string &message) {
  std::string status_text;
  switch (status_code) {
  case 400:
    status_text = "Bad Request";
    break;
  default:
    status_text = "Error";
    break;
  }
  response_ = "HTTP/1.1 " + std::to_string(status_code) + " " + status_text +
              "\r\n\r\n";
  boost::asio::async_write(socket_, boost::asio::buffer(response_),
                           boost::bind(&session::handle_write,
                                       shared_from_this(),
                                       boost::asio::placeholders::error));
}

void session::start() {
  std::string client_info = get_remote_endpoint_info();
  if (client_info == "unknown") {
    BOOST_LOG_TRIVIAL(warning) << "Failed to get remote endpoint";
  }

  BOOST_LOG_TRIVIAL(info) << "New session started from " << client_info;

  // Use shared_from_this() to keep the session alive during async operation
  boost::asio::async_read_until(
      socket_, request_buf_, "\r\n\r\n",
      boost::bind(&session::handle_read, shared_from_this(),
                  boost::asio::placeholders::error,
                  boost::asio::placeholders::bytes_transferred));
}

void session::handle_read(const boost::system::error_code &error,
                          size_t bytes_transferred) {
  if (!error) {
    // Find the end of HTTP headers by looking for "\r\n\r\n" (blank line)
    const char *buf_data =
        boost::asio::buffer_cast<const char *>(request_buf_.data());
    size_t buf_size = request_buf_.size();
    size_t header_size = 0;
    for (size_t i = 0; i < buf_size - 3; ++i) {
      if (buf_data[i] == '\r' && buf_data[i + 1] == '\n' &&
          buf_data[i + 2] == '\r' && buf_data[i + 3] == '\n') {
        header_size = i + 4; // Include the delimiter in header size
        break;
      }
    }
    if (header_size == 0) {
      BOOST_LOG_TRIVIAL(error) << "Invalid request: no header delimiter.";
      send_error_response(400, "Bad Request");
      return;
    }

    std::string raw_headers(buf_data, header_size);

    std::string client_info = get_remote_endpoint_info();

    BOOST_LOG_TRIVIAL(info) << "Received headers (" << header_size
                            << " bytes) from " << client_info;

    if (!parse_http_request(raw_headers, &req_)) {
      BOOST_LOG_TRIVIAL(error) << "Invalid request: failed to parse headers.";
      send_error_response(400, "Bad Request");
      return;
    }

    // Consume headers from buffer
    request_buf_.consume(header_size);

    // Check if request has a body by looking for Content-Length header
    auto cl_it = req_.headers.find("Content-Length");
    size_t content_length = 0;
    if (cl_it != req_.headers.end()) {
      try {
        content_length = std::stoul(cl_it->second);
      } catch (...) {
        BOOST_LOG_TRIVIAL(error) << "Invalid Content-Length.";
        send_error_response(400, "Bad Request");
        return;
      }
    }

    // Check if we already have all the body data in our buffer
    size_t available = request_buf_.size();
    if (available >= content_length) {
      const char *body_data =
          boost::asio::buffer_cast<const char *>(request_buf_.data());
      req_.body.assign(body_data, content_length);
      request_buf_.consume(content_length);
      BOOST_LOG_TRIVIAL(info)
          << "Received body (" << content_length << " bytes) from buffer.";
      process_request();
    } else {
      // Body is incomplete, save what we have and read the rest
      const char *body_data =
          boost::asio::buffer_cast<const char *>(request_buf_.data());
      req_.body.assign(body_data, available);
      request_buf_.consume(available);
      BOOST_LOG_TRIVIAL(info)
          << "Received partial body (" << available << " bytes), reading more.";
      boost::asio::async_read(
          socket_, request_buf_,
          boost::asio::transfer_exactly(content_length - available),
          boost::bind(&session::handle_body_read, shared_from_this(),
                      boost::asio::placeholders::error,
                      boost::asio::placeholders::bytes_transferred));
    }
  } else {
    std::string client_info = get_remote_endpoint_info();

    BOOST_LOG_TRIVIAL(error) << "Error in handle_read from " << client_info
                             << ": " << error.message();
    // Session will be automatically cleaned up when shared_ptr goes out of
    // scope
  }
}

void session::handle_body_read(const boost::system::error_code &error,
                               size_t bytes_transferred) {
  if (!error) {
    const char *body_data =
        boost::asio::buffer_cast<const char *>(request_buf_.data());
    req_.body.append(body_data, bytes_transferred);
    request_buf_.consume(bytes_transferred);
    BOOST_LOG_TRIVIAL(info) << "Received additional body (" << bytes_transferred
                            << " bytes), total " << req_.body.length();
    process_request();
  } else {
    BOOST_LOG_TRIVIAL(error)
        << "Error in handle_body_read: " << error.message();
    // Session will be automatically cleaned up when shared_ptr goes out of
    // scope
  }
}

std::shared_ptr<RequestHandlerFactory>
session::select_handler(const std::string &path) {
  std::shared_ptr<RequestHandlerFactory> selected_factory = nullptr;
  size_t max_prefix_length = 0;

  for (const auto &entry : handlers_) {
    const std::string &prefix = entry.first;
    if (path.rfind(prefix, 0) == 0 && prefix.length() > max_prefix_length) {
      max_prefix_length = prefix.length();
      selected_factory = entry.second;
    }
  }
  return selected_factory;
}

std::string session::serialize_response(const HttpResponse &resp) {
  std::string status_msg;
  switch (resp.status) {
  case 200:
    status_msg = "OK";
    break;
  case 400:
    status_msg = "Bad Request";
    break;
  case 401:
    status_msg = "Unauthorized";
    break;
  case 302:
    status_msg = "Found";
    break;
  case 404:
    status_msg = "Not Found";
    break;
  case 405:
    status_msg = "Method Not Allowed";
    break;
  case 500:
    status_msg = "Internal Server Error";
    break;
  default:
    status_msg = "Unknown";
    break;
  }

  std::stringstream ss;
  ss << "HTTP/1.1 " << resp.status << " " << status_msg << "\r\n";

  // Create a copy of headers to add Content-Length if it's not present.
  auto headers = resp.headers;
  if (headers.find("Content-Length") == headers.end()) {
    headers["Content-Length"] = std::to_string(resp.body.length());
  }

  for (const auto &h : headers) {
    ss << h.first << ": " << h.second << "\r\n";
  }
  ss << "\r\n" << resp.body;
  return ss.str();
}

void session::process_request() {
  std::string username;
  if (auth_manager_ && !auth_manager_->validate_request(req_, username)) {
    HttpResponse resp;
    resp.status = 401;
    resp.headers["WWW-Authenticate"] = "Basic realm=\"server\"";
    resp.body = "401 Unauthorized";
    response_ = serialize_response(resp);

    std::string client_info = get_remote_endpoint_info();
    BOOST_LOG_TRIVIAL(warning) << "[WARN] Authentication failed on "
                               << req_.path << " from IP " << client_info;

    boost::asio::async_write(socket_, boost::asio::buffer(response_),
                             boost::bind(&session::handle_write,
                                         shared_from_this(),
                                         boost::asio::placeholders::error));
    return;
  }

  // If authenticated, we could attach the username to headers or request
  // context The design doc mentions "Attach username to request context" For
  // now, let's add it to headers so handlers can see it if needed? Or just log
  // it.
  if (!username.empty()) {
    // req_.authenticated_user = username; // If we extended HttpRequest
    // "Request Context Extension" in PDF suggests extending HttpRequest.
    // But I haven't modified HttpRequest struct yet.
    // Let's add it as a custom header for now, which is a common way to pass
    // auth info downstream.
    req_.authenticated_user = username;
  }
  auto selected_factory = select_handler(req_.path);

  std::unique_ptr<HttpResponse> resp_ptr;
  if (selected_factory) {
    auto handler = selected_factory->create();
    resp_ptr = handler->handle_request(req_);
  } else {
    NotFoundHandler nf("/");
    resp_ptr = nf.handle_request(req_);
    BOOST_LOG_TRIVIAL(info) << "No handler found for path: " << req_.path;
  }

  response_ = serialize_response(*resp_ptr);

  std::string client_info = get_remote_endpoint_info();

  BOOST_LOG_TRIVIAL(info) << "Responding with status " << resp_ptr->status
                          << " to request from " << client_info << " for path "
                          << req_.path;

  // Machine-parsable log output for GCP monitoring
  std::string handler_name =
      (selected_factory ? typeid(*selected_factory).name() : "NotFoundHandler");

  BOOST_LOG_TRIVIAL(info) << "[ResponseMetrics] "
                          << "status:" << resp_ptr->status << " "
                          << "path:" << req_.path << " "
                          << "client:" << client_info << " "
                          << "handler:" << handler_name;

  boost::asio::async_write(socket_, boost::asio::buffer(response_),
                           boost::bind(&session::handle_write,
                                       shared_from_this(),
                                       boost::asio::placeholders::error));
}

void session::handle_write(const boost::system::error_code &error) {
  std::string client_info = get_remote_endpoint_info();

  if (!error) {
    BOOST_LOG_TRIVIAL(info) << "Response successfully sent to " << client_info;
    boost::system::error_code ignored_ec;
    socket_.shutdown(tcp::socket::shutdown_both, ignored_ec);
  } else {
    BOOST_LOG_TRIVIAL(error) << "Error in handle_write to " << client_info
                             << ": " << error.message();
  }
  // Session automatically cleaned up when the last shared_ptr reference expires
}

bool parse_http_request(const std::string &raw_headers, HttpRequest *req) {
  std::stringstream ss(raw_headers);
  std::string line;
  if (!std::getline(ss, line))
    return false;
  if (!line.empty() && line.back() == '\r')
    line.pop_back();
  std::stringstream first_line(line);
  if (!(first_line >> req->method >> req->path >> req->version))
    return false;

  while (std::getline(ss, line)) {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    if (line.empty())
      break;
    size_t colon_pos = line.find(':');
    if (colon_pos == std::string::npos)
      return false;
    std::string key = line.substr(0, colon_pos);
    std::string value = line.substr(colon_pos + 1);
    value.erase(0, value.find_first_not_of(" \t"));
    req->headers[key] = value;
  }
  return true;
}
