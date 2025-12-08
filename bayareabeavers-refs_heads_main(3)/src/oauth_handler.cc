#include "oauth_handler.h"
#include "logger.h"
#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>
#include <curl/curl.h>
#include <iostream>
#include <random>
#include <sstream>

// Callback for CURL to write response data into a string
size_t WriteCallback(void *contents, size_t size, size_t nmemb,
                     std::string *s) {
  size_t newLength = size * nmemb;
  try {
    s->append((char *)contents, newLength);
  } catch (std::bad_alloc &e) {
    return 0;
  }
  return newLength;
}

std::string generate_token() {
  static const char alphanum[] = "0123456789"
                                 "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                 "abcdefghijklmnopqrstuvwxyz";
  std::string tmp_s;
  tmp_s.reserve(32);

  static std::random_device rd;
  static std::mt19937 gen(rd());
  static std::uniform_int_distribution<> dis(0, sizeof(alphanum) - 2);

  for (int i = 0; i < 32; ++i) {
    tmp_s += alphanum[dis(gen)];
  }
  return tmp_s;
}

std::string OAuthHandler::url_encode(const std::string &value) {
  CURL *curl = curl_easy_init();
  if (!curl) {
    BOOST_LOG_TRIVIAL(error) << "Failed to initialize CURL for URL encoding.";
    return value; // Return original value on error
  }
  char *escaped = curl_easy_escape(curl, value.c_str(), value.length());
  std::string encoded_value = escaped;
  curl_free(escaped);
  curl_easy_cleanup(curl);
  return encoded_value;
}

OAuthHandler::OAuthHandler(const std::string &prefix,
                           const std::string &client_id,
                           const std::string &client_secret,
                           const std::string &redirect_uri,
                           std::shared_ptr<AuthManager> auth_manager)
    : RequestHandler(prefix), client_id_(client_id),
      client_secret_(client_secret), redirect_uri_(redirect_uri),
      auth_manager_(auth_manager) {}

std::unique_ptr<HttpResponse>

OAuthHandler::handle_request(const HttpRequest &req) {

  auto resp = std::make_unique<HttpResponse>();

  // 1. Check if this is a callback (contains "code=" query param).

  // The current request parser includes the query string in req.path.

  std::size_t query_pos = req.path.find('?');

  std::string path_only =

      (query_pos == std::string::npos) ? req.path
                                       : req.path.substr(0, query_pos);

  // If path matches prefix (e.g. /login), and no code, redirect to Google

  if (path_only == prefix_ && req.path.find("code=") == std::string::npos) {
    std::string auth_url = "https://accounts.google.com/o/oauth2/v2/auth";
    auth_url += "?client_id=" + client_id_;
    auth_url +=
        "&redirect_uri=" + url_encode(redirect_uri_); // URL-encode redirect_uri
    auth_url += "&response_type=code";
    auth_url += "&scope=email%20profile";
    auth_url += "&access_type=online";

    resp->status = 302;
    resp->headers["Location"] = auth_url;
    return resp;
  }

  // If code is present, exchange it
  if (query_pos != std::string::npos) {
    std::string query = req.path.substr(query_pos + 1);
    if (query.find("code=") != std::string::npos) {
      std::string code;
      // Simple parsing
      std::size_t start = query.find("code=") + 5;
      std::size_t end = query.find('&', start);
      if (end == std::string::npos) {
        code = query.substr(start);
      } else {
        code = query.substr(start, end - start);
      }

      std::string access_token, email;
      if (exchange_code_for_token(code, access_token, email)) {
        // Validate UCLA domain
        if (email.size() < 9 ||
            (email.substr(email.size() - 9) != "@ucla.edu" &&
             (email.size() < 11 ||
              email.substr(email.size() - 11) != "@g.ucla.edu"))) {
          resp->status = 403;
          resp->body = "Access Denied: Only UCLA accounts are allowed.";
          return resp;
        }

        // Generate session token and cookie
        std::string token = generate_token();
        if (auth_manager_) {
          auth_manager_->add_session(token, email);
          resp->headers["Set-Cookie"] =
              "session_id=" + token + "; Path=/; HttpOnly";
        } else {
          BOOST_LOG_TRIVIAL(warning)
              << "AuthManager not set in OAuthHandler, session not created.";
        }

        resp->status = 200;
        resp->headers["Content-Type"] = "text/html";
        resp->body = "<html><body><h1>Login Successful</h1>";
        resp->body += "<p>Welcome, " + email + "!</p>";
        resp->body += "</body></html>";
      } else {
        resp->status = 500;
        resp->body = "OAuth Exchange Failed";
      }
      return resp;
    }
  }

  resp->status = 400;
  resp->body = "Bad OAuth Request";
  return resp;
}

bool OAuthHandler::exchange_code_for_token(const std::string &code,
                                           std::string &access_token,
                                           std::string &email) {
  CURL *curl;
  CURLcode res;
  std::string readBuffer;

  curl = curl_easy_init();
  if (curl) {
    std::string post_fields = "code=" + code + "&client_id=" + client_id_ +
                              "&client_secret=" + client_secret_ +
                              "&redirect_uri=" + redirect_uri_ +
                              "&grant_type=authorization_code";

    curl_easy_setopt(curl, CURLOPT_URL, "https://oauth2.googleapis.com/token");
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_fields.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuffer);

    res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
      BOOST_LOG_TRIVIAL(error) << "CURL failed: " << curl_easy_strerror(res);
      return false;
    }

    // Parse JSON
    try {
      std::stringstream ss(readBuffer);
      boost::property_tree::ptree pt;
      boost::property_tree::read_json(ss, pt);
      access_token = pt.get<std::string>("access_token");
    } catch (std::exception &e) {
      BOOST_LOG_TRIVIAL(error) << "JSON parse error: " << e.what();
      return false;
    }
  }

  // Now get user info
  return get_user_info(access_token, email);
}

bool OAuthHandler::get_user_info(const std::string &access_token,
                                 std::string &email) {
  CURL *curl;
  CURLcode res;
  std::string readBuffer;

  curl = curl_easy_init();
  if (curl) {
    std::string url =
        "https://www.googleapis.com/oauth2/v1/userinfo?access_token=" +
        access_token;

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuffer);

    res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
      return false;
    }

    try {
      std::stringstream ss(readBuffer);
      boost::property_tree::ptree pt;
      boost::property_tree::read_json(ss, pt);
      email = pt.get<std::string>("email");
      return true;
    } catch (...) {
      return false;
    }
  }
  return false;
}

OAuthHandlerFactory::OAuthHandlerFactory(const std::string &prefix,
                                         const std::string &client_id,
                                         const std::string &client_secret,
                                         const std::string &redirect_uri)
    : prefix_(prefix), client_id_(client_id), client_secret_(client_secret),
      redirect_uri_(redirect_uri) {}

std::unique_ptr<RequestHandler> OAuthHandlerFactory::create() {
  return std::make_unique<OAuthHandler>(prefix_, client_id_, client_secret_,
                                        redirect_uri_, auth_manager_);
}

void OAuthHandlerFactory::set_auth_manager(
    std::shared_ptr<AuthManager> auth_manager) {
  auth_manager_ = auth_manager;
}
