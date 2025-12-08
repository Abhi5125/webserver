#include "user_info_handler.h"
#include "logger.h"
#include <sstream>

std::unique_ptr<HttpResponse>
UserInfoHandler::handle_request(const HttpRequest &req) {
  auto res = std::make_unique<HttpResponse>();

  res->status = 200;
  res->headers["Content-Type"] = "text/html";

  std::stringstream ss;
  ss << "<!DOCTYPE html>\n"
     << "<html>\n"
     << "<head>\n"
     << "    <title>User Information</title>\n"
     << "    <style>\n"
     << "        body { font-family: Arial, sans-serif; margin: 40px; }\n"
     << "        .container { max-width: 800px; margin: 0 auto; }\n"
     << "        .auth-info { background: #f0f0f0; padding: 20px; "
        "border-radius: 5px; margin: 20px 0; }\n"
     << "        .protected { color: green; font-weight: bold; }\n"
     << "        .not-authenticated { color: red; }\n"
     << "    </style>\n"
     << "</head>\n"
     << "<body>\n"
     << "    <div class=\"container\">\n"
     << "        <h1>User Information Page</h1>\n";

  if (!req.authenticated_user.empty()) {
    ss << "        <div class=\"auth-info\">\n"
       << "            <h2 class=\"protected\">Authenticated User</h2>\n"
       << "            <p><strong>Username:</strong> " << req.authenticated_user
       << "</p>\n"
       << "            <p><strong>Access Level:</strong> Authenticated</p>\n"
       << "            <p>You have access to protected resources.</p>\n"
       << "        </div>\n";
  } else {
    ss << "        <div class=\"auth-info\">\n"
       << "            <h2 class=\"not-authenticated\">Not "
          "Authenticated</h2>\n"
       << "            <p>You are not logged in. This page shows basic "
          "information.</p>\n"
       << "            <p>To see user details, access a protected page with "
          "Basic Authentication.</p>\n"
       << "        </div>\n";
  }

  ss << "        <div>\n"
     << "            <h3>Request Details:</h3>\n"
     << "            <p><strong>Method:</strong> " << req.method << "</p>\n"
     << "            <p><strong>Path:</strong> " << req.path << "</p>\n"
     << "            <p><strong>User-Agent:</strong> "
     << (req.headers.count("User-Agent") ? req.headers.at("User-Agent")
                                         : "Not specified")
     << "</p>\n"
     << "        </div>\n"
     << "        <hr>\n"
     << "        <p><a href=\"/\">Home</a> | <a "
        "href=\"/protected/userinfo\">Protected User Info</a></p>\n"
     << "    </div>\n"
     << "</body>\n"
     << "</html>\n";

  res->body = ss.str();
  return res;
}