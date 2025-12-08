// crud_handler.cc
//
// Implementation of CRUD API request handler for managing JSON entities.
//
// Current Status:
//   - CREATE (POST): Fully implemented - creates entities with auto-generated
//   IDs
//   - RETRIEVE (GET with ID): Fully implemented - retrieves entity data by ID
//   - UPDATE (PUT with ID): Fully implemented - updates or creates entity with
//   specific ID
//   - DELETE (DELETE): Fully implemented - deletes entity by ID, returns 404 if
//   not found
//   - LIST (GET without ID): Fully implemented - returns JSON array of IDs
//   sorted numerically/alphabetically

#include "crud_handler.h"
#include "logger.h"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

// Constructor
CrudHandler::CrudHandler(const std::string &location_path,
                         const std::string &data_path)
    : RequestHandler(location_path), location_path_(location_path),
      data_path_(data_path) {
  BOOST_LOG_TRIVIAL(info) << "CrudHandler initialized with location_path: "
                          << location_path_ << ", data_path: " << data_path_;
}

// Main request handler
std::unique_ptr<HttpResponse>
CrudHandler::handle_request(const HttpRequest &req) {
  BOOST_LOG_TRIVIAL(info) << "CrudHandler received request: " << req.method
                          << " " << req.path;

  if (!req.authenticated_user.empty()) {
    BOOST_LOG_TRIVIAL(info)
        << "CRUD operation by user: " << req.authenticated_user;
  }

  std::string entity, id;
  if (!parse_path(req.path, entity, id)) {
    BOOST_LOG_TRIVIAL(error) << "Invalid path format: " << req.path;
    return create_response(http::status::bad_request,
                           "{\"error\": \"Invalid path format\"}");
  }

  // Route to appropriate handler based on method
  if (req.method == "POST") {
    // POST is only valid without an ID (create new entity)
    if (!id.empty()) {
      return create_response(http::status::bad_request,
                             "{\"error\": \"POST should not include an ID\"}");
    }
    return handle_create(req, entity);
  } else if (req.method == "GET") {
    // GET with ID retrieves entity, GET without ID lists entities
    if (id.empty()) {
      return handle_list(req, entity);
    } else {
      return handle_retrieve(req, entity, id);
    }
  } else if (req.method == "PUT") {
    // PUT requires an ID (update or create specific entity)
    if (id.empty()) {
      return create_response(http::status::bad_request,
                             "{\"error\": \"PUT requires an ID in the path\"}");
    }
    return handle_update(req, entity, id);
  } else if (req.method == "DELETE") {
    // DELETE requires an ID
    if (id.empty()) {
      return create_response(
          http::status::bad_request,
          "{\"error\": \"DELETE requires an ID in the path\"}");
    }
    return handle_delete(req, entity, id);
  } else {
    return create_response(http::status::method_not_allowed,
                           "{\"error\": \"Method not allowed\"}");
  }
}

// Helper to create HTTP responses
std::unique_ptr<HttpResponse>
CrudHandler::create_response(http::status status, const std::string &body,
                             const std::string &content_type) {
  auto res = std::make_unique<HttpResponse>();
  res->status = static_cast<int>(status);
  res->body = body;
  res->headers["Content-Type"] = content_type;
  return res;
}

// Handle CREATE (POST) operation
std::unique_ptr<HttpResponse>
CrudHandler::handle_create(const HttpRequest &req, const std::string &entity) {
  BOOST_LOG_TRIVIAL(info) << "CREATE operation for entity: " << entity;

  // Validate that body is not empty
  if (req.body.empty()) {
    BOOST_LOG_TRIVIAL(error) << "CREATE request has empty body";
    return create_response(http::status::bad_request,
                           "{\"error\": \"Request body cannot be empty\"}");
  }

  // Create entity directory if it doesn't exist
  std::string entity_path = data_path_ + "/" + entity;
  try {
    if (!fs::exists(entity_path)) {
      fs::create_directories(entity_path);
      BOOST_LOG_TRIVIAL(info) << "Created directory: " << entity_path;
    }
  } catch (const fs::filesystem_error &e) {
    BOOST_LOG_TRIVIAL(error) << "Failed to create directory: " << e.what();
    return create_response(
        http::status::internal_server_error,
        "{\"error\": \"Failed to create storage directory\"}");
  }

  // Get next available ID
  int next_id = get_next_id(entity_path);
  if (next_id < 0) {
    BOOST_LOG_TRIVIAL(error) << "Failed to get next ID for entity: " << entity;
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Failed to generate ID\"}");
  }

  // Write data to file
  std::string file_path = entity_path + "/" + std::to_string(next_id);
  try {
    std::ofstream file(file_path);
    if (!file.is_open()) {
      BOOST_LOG_TRIVIAL(error)
          << "Failed to open file for writing: " << file_path;
      return create_response(http::status::internal_server_error,
                             "{\"error\": \"Failed to create entity file\"}");
    }
    file << req.body;
    file.close();
    BOOST_LOG_TRIVIAL(info)
        << "Created entity with ID: " << next_id << " at path: " << file_path;
  } catch (const std::exception &e) {
    BOOST_LOG_TRIVIAL(error) << "Exception writing file: " << e.what();
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Failed to write entity data\"}");
  }

  // Return the ID in JSON format
  std::string response_body = "{\"id\": " + std::to_string(next_id) + "}";
  return create_response(http::status::created, response_body);
}

// Handle RETRIEVE (GET) operation
std::unique_ptr<HttpResponse>
CrudHandler::handle_retrieve(const HttpRequest &req, const std::string &entity,
                             const std::string &id) {
  BOOST_LOG_TRIVIAL(info) << "RETRIEVE operation for entity: " << entity
                          << ", id: " << id;

  // Build file path
  std::string file_path = data_path_ + "/" + entity + "/" + id;

  // Check if file exists
  if (!fs::exists(file_path)) {
    return create_response(http::status::not_found,
                           "{\"error\": \"ID does not exist\"}");
  }

  // Read file contents
  try {
    std::ifstream file(file_path);
    if (!file.is_open()) {
      BOOST_LOG_TRIVIAL(error)
          << "Failed to open file for reading: " << file_path;
      return create_response(http::status::internal_server_error,
                             "{\"error\": \"Failed to read entity\"}");
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();
    file.close();

    BOOST_LOG_TRIVIAL(info) << "Retrieved entity with ID: " << id;
    return create_response(http::status::ok, content);
  } catch (const std::exception &e) {
    BOOST_LOG_TRIVIAL(error) << "Exception reading file: " << e.what();
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Failed to read entity data\"}");
  }
}

// Handle UPDATE (PUT) operation
std::unique_ptr<HttpResponse>
CrudHandler::handle_update(const HttpRequest &req, const std::string &entity,
                           const std::string &id) {
  BOOST_LOG_TRIVIAL(info) << "UPDATE operation for entity: " << entity
                          << ", id: " << id;

  // Validate that body is not empty
  if (req.body.empty()) {
    BOOST_LOG_TRIVIAL(error) << "UPDATE request has empty body";
    return create_response(http::status::bad_request,
                           "{\"error\": \"Request body cannot be empty\"}");
  }

  // Create entity directory if it doesn't exist
  std::string entity_path = data_path_ + "/" + entity;
  try {
    if (!fs::exists(entity_path)) {
      fs::create_directories(entity_path);
      BOOST_LOG_TRIVIAL(info) << "Created directory: " << entity_path;
    }
  } catch (const fs::filesystem_error &e) {
    BOOST_LOG_TRIVIAL(error) << "Failed to create directory: " << e.what();
    return create_response(
        http::status::internal_server_error,
        "{\"error\": \"Failed to create storage directory\"}");
  }

  // Check if entity already exists (for status code determination)
  std::string file_path = entity_path + "/" + id;
  bool is_new = !fs::exists(file_path);

  // Write data to file
  try {
    std::ofstream file(file_path);
    if (!file.is_open()) {
      BOOST_LOG_TRIVIAL(error)
          << "Failed to open file for writing: " << file_path;
      return create_response(http::status::internal_server_error,
                             "{\"error\": \"Failed to write entity file\"}");
    }
    file << req.body;
    file.close();

    if (is_new) {
      BOOST_LOG_TRIVIAL(info)
          << "Created entity with ID: " << id << " at path: " << file_path;
      // Return 201 Created for new entities
      std::string response_body = "{\"id\": " + id + "}";
      return create_response(http::status::created, response_body);
    } else {
      BOOST_LOG_TRIVIAL(info)
          << "Updated entity with ID: " << id << " at path: " << file_path;
      // Return 200 OK for updates
      return create_response(http::status::ok, "{\"id\": " + id + "}");
    }
  } catch (const std::exception &e) {
    BOOST_LOG_TRIVIAL(error) << "Exception writing file: " << e.what();
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Failed to write entity data\"}");
  }
}

// Handle DELETE operation
std::unique_ptr<HttpResponse>
CrudHandler::handle_delete(const HttpRequest &req, const std::string &entity,
                           const std::string &id) {
  BOOST_LOG_TRIVIAL(info) << "DELETE operation for entity: " << entity
                          << ", id: " << id;

  // Build file path
  std::string file_path = data_path_ + "/" + entity + "/" + id;

  // Check if file exists
  if (!fs::exists(file_path)) {
    BOOST_LOG_TRIVIAL(info) << "Entity not found for deletion: " << file_path;
    return create_response(http::status::not_found,
                           "{\"error\": \"Entity not found\"}");
  }

  // Delete the file
  try {
    if (fs::remove(file_path)) {
      BOOST_LOG_TRIVIAL(info) << "Successfully deleted entity with ID: " << id
                              << " from path: " << file_path;
      // Return 200 OK with a success message
      return create_response(http::status::ok,
                             "{\"message\": \"Deleted successfully\"}");
    } else {
      BOOST_LOG_TRIVIAL(error) << "Failed to delete file: " << file_path;
      return create_response(http::status::internal_server_error,
                             "{\"error\": \"Failed to delete entity\"}");
    }
  } catch (const fs::filesystem_error &e) {
    BOOST_LOG_TRIVIAL(error) << "Filesystem error deleting file: " << e.what();
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Failed to delete entity\"}");
  } catch (const std::exception &e) {
    BOOST_LOG_TRIVIAL(error) << "Exception deleting file: " << e.what();
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Failed to delete entity\"}");
  }
}

// Handle LIST operation
std::unique_ptr<HttpResponse>
CrudHandler::handle_list(const HttpRequest &req, const std::string &entity) {
  BOOST_LOG_TRIVIAL(info) << "LIST operation for entity: " << entity;

  std::string entity_path = data_path_ + "/" + entity;

  // If entity type does not exist, return empty array
  if (!fs::exists(entity_path)) {
    BOOST_LOG_TRIVIAL(info) << "Entity type does not exist: " << entity_path;
    return create_response(http::status::ok, "[]");
  }

  // Check if path is a directory
  if (!fs::is_directory(entity_path)) {
    BOOST_LOG_TRIVIAL(error)
        << "Entity path is not a directory: " << entity_path;
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Invalid entity storage\"}");
  }

  // Collect all IDs in the directory
  std::vector<std::string> ids;
  try {
    for (const auto &entry : fs::directory_iterator(entity_path)) {
      if (entry.is_regular_file()) {
        std::string filename = entry.path().filename().string();
        ids.push_back(filename);
      }
    }
  } catch (const fs::filesystem_error &e) {
    BOOST_LOG_TRIVIAL(error)
        << "Filesystem error listing entities: " << e.what();
    return create_response(http::status::internal_server_error,
                           "{\"error\": \"Failed to list entities\"}");
  }

  // Sort IDs for consistent ordering
  // Try to sort numerically if possible, otherwise alphabetically
  std::sort(ids.begin(), ids.end(),
            [](const std::string &a, const std::string &b) {
              try {
                int num_a = std::stoi(a);
                int num_b = std::stoi(b);
                return num_a < num_b;
              } catch (...) { // if any error is thrown, sort alphabetically
                return a < b;
              }
            });

  // Build JSON array response
  std::string response_body = "[";
  for (size_t i = 0; i < ids.size(); ++i) {
    bool is_numeric = true;
    try {
      std::stoi(ids[i]);
    } catch (...) { // if any error is thrown, it is not numeric
      is_numeric = false;
    }

    if (is_numeric) {
      response_body += ids[i];
    } else {
      response_body += "\"" + ids[i] + "\"";
    }

    if (i < ids.size() - 1) {
      response_body += ", ";
    }
  }
  response_body += "]";

  BOOST_LOG_TRIVIAL(info) << "Listed " << ids.size()
                          << " entities for type: " << entity;
  return create_response(http::status::ok, response_body);
}

// Parse the request path to extract entity and id
// Expected format: /api/EntityName or /api/EntityName/id
bool CrudHandler::parse_path(const std::string &path, std::string &entity,
                             std::string &id) {
  // Remove the location prefix
  if (path.find(location_path_) != 0) {
    BOOST_LOG_TRIVIAL(error)
        << "Path does not start with location_path: " << path;
    return false;
  }

  std::string remaining = path.substr(location_path_.length());

  // Remove leading slash if present
  if (!remaining.empty() && remaining[0] == '/') {
    remaining = remaining.substr(1);
  }

  // If remaining is empty, it's invalid
  if (remaining.empty()) {
    return false;
  }

  // Split by '/'
  size_t slash_pos = remaining.find('/');
  if (slash_pos == std::string::npos) {
    // No slash, just entity name
    entity = remaining;
    id = "";
  } else {
    // Has slash, entity/id format
    entity = remaining.substr(0, slash_pos);
    id = remaining.substr(slash_pos + 1);

    // Check if there are more slashes (invalid)
    if (id.find('/') != std::string::npos) {
      return false;
    }
  }

  return true;
}

// Find the next available ID for a new entity
int CrudHandler::get_next_id(const std::string &entity_path) {
  try {
    int max_id = 0;

    // Check if directory exists
    if (!fs::exists(entity_path)) {
      return 1; // Start from 1 if directory doesn't exist yet
    }

    // Iterate through files in the directory
    for (const auto &entry : fs::directory_iterator(entity_path)) {
      if (entry.is_regular_file()) {
        std::string filename = entry.path().filename().string();
        try {
          int file_id = std::stoi(filename);
          if (file_id > max_id) {
            max_id = file_id;
          }
        } catch (const std::exception &) {
          // Ignore files with non-numeric names
          BOOST_LOG_TRIVIAL(warning)
              << "Ignoring non-numeric filename: " << filename;
        }
      }
    }

    return max_id + 1;
  } catch (const fs::filesystem_error &e) {
    BOOST_LOG_TRIVIAL(error) << "Filesystem error in get_next_id: " << e.what();
    return -1; // Error indicator
  }
}
