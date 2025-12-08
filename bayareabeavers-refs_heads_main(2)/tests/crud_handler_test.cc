#include "config_parser.h"
#include "crud_handler.h"
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <map>
#include <string>
#include <unistd.h>

namespace fs = std::filesystem;

// Base test fixture for CRUD handler tests
class CrudHandlerTest : public ::testing::Test {
protected:
  void SetUp() override {
    // Create a temporary directory for CRUD data
    temp_dir = fs::temp_directory_path() / "crud_test_data";
    fs::create_directory(temp_dir);
  }

  void TearDown() override { fs::remove_all(temp_dir); }

  // Helper to create a CrudHandler with test configuration
  std::unique_ptr<CrudHandler>
  create_handler(const std::string &location_path) {
    return std::make_unique<CrudHandler>(location_path, temp_dir.string());
  }

  // Helper to count files in a directory
  int count_files(const std::string &path) {
    int count = 0;
    if (fs::exists(path)) {
      for (const auto &entry : fs::directory_iterator(path)) {
        if (entry.is_regular_file()) {
          count++;
        }
      }
    }
    return count;
  }

  // Helper to read file contents
  std::string read_file(const std::string &path) {
    std::ifstream file(path);
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
  }

  fs::path temp_dir;
};

// CREATE Operation Tests
// Test suite specifically for CREATE (POST) operations
class CrudHandlerCreateTest : public CrudHandlerTest {};

// Test CREATE operation with valid JSON
TEST_F(CrudHandlerCreateTest, ValidEntity) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/Shoes";
  req.version = "HTTP/1.1";
  req.headers["Content-Type"] = "application/json";
  req.body = "{\"brand\": \"Nike\", \"size\": 10}";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 201); // HTTP 201 Created
  EXPECT_EQ(res->headers["Content-Type"], "application/json");
  EXPECT_TRUE(res->body.find("\"id\"") != std::string::npos);
  EXPECT_TRUE(res->body.find("1") != std::string::npos); // First ID should be 1

  // Verify file was created
  std::string entity_path = temp_dir.string() + "/Shoes";
  EXPECT_TRUE(fs::exists(entity_path));
  EXPECT_EQ(count_files(entity_path), 1);

  // Verify file contents
  std::string file_path = entity_path + "/1";
  EXPECT_TRUE(fs::exists(file_path));
  EXPECT_EQ(read_file(file_path), req.body);
}

// Test CREATE operation with multiple entities
TEST_F(CrudHandlerCreateTest, MultipleEntities) {
  auto handler = create_handler("/api");

  // Create first entity
  HttpRequest req1;
  req1.method = "POST";
  req1.path = "/api/Books";
  req1.body = "{\"title\": \"Book1\"}";

  auto res1 = handler->handle_request(req1);
  EXPECT_EQ(res1->status, 201);
  EXPECT_TRUE(res1->body.find("\"id\": 1") != std::string::npos);

  // Create second entity
  HttpRequest req2;
  req2.method = "POST";
  req2.path = "/api/Books";
  req2.body = "{\"title\": \"Book2\"}";

  auto res2 = handler->handle_request(req2);
  EXPECT_EQ(res2->status, 201);
  EXPECT_TRUE(res2->body.find("\"id\": 2") != std::string::npos);

  // Verify two files exist
  std::string entity_path = temp_dir.string() + "/Books";
  EXPECT_EQ(count_files(entity_path), 2);
}

// Test CREATE with different entity types
TEST_F(CrudHandlerCreateTest, DifferentEntityTypes) {
  auto handler = create_handler("/api");

  // Create Shoes entity
  HttpRequest req1;
  req1.method = "POST";
  req1.path = "/api/Shoes";
  req1.body = "{\"brand\": \"Nike\"}";

  auto res1 = handler->handle_request(req1);
  EXPECT_EQ(res1->status, 201);
  EXPECT_TRUE(res1->body.find("\"id\": 1") != std::string::npos);

  // Create Books entity (should also start at ID 1)
  HttpRequest req2;
  req2.method = "POST";
  req2.path = "/api/Books";
  req2.body = "{\"title\": \"Book1\"}";

  auto res2 = handler->handle_request(req2);
  EXPECT_EQ(res2->status, 201);
  EXPECT_TRUE(res2->body.find("\"id\": 1") != std::string::npos);

  // Verify separate directories exist
  EXPECT_TRUE(fs::exists(temp_dir / "Shoes"));
  EXPECT_TRUE(fs::exists(temp_dir / "Books"));
}

// Test CREATE with empty body (should fail)
TEST_F(CrudHandlerCreateTest, WithEmptyBody) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/Shoes";
  req.body = "";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400); // Bad Request
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test CREATE with ID in path (should fail - POST shouldn't have ID)
TEST_F(CrudHandlerCreateTest, WithIdInPath) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/Shoes/1";
  req.body = "{\"brand\": \"Nike\"}";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400); // Bad Request
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// RETRIEVE Operation Tests
// Test suite specifically for RETRIEVE (GET with ID) operations
class CrudHandlerRetrieveTest : public CrudHandlerTest {};

// Test RETRIEVE operation with existing entity
TEST_F(CrudHandlerRetrieveTest, ExistingEntity) {
  auto handler = create_handler("/api");

  // First create an entity
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/Shoes";
  create_req.body = "{\"brand\": \"Nike\", \"size\": 10}";
  auto create_res = handler->handle_request(create_req);
  EXPECT_EQ(create_res->status, 201);

  // Now retrieve it
  HttpRequest req;
  req.method = "GET";
  req.path = "/api/Shoes/1";
  req.version = "HTTP/1.1";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->headers["Content-Type"], "application/json");
  EXPECT_EQ(res->body, "{\"brand\": \"Nike\", \"size\": 10}");
}

// Test RETRIEVE with non-existent entity
TEST_F(CrudHandlerRetrieveTest, NonExistentEntity) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "GET";
  req.path = "/api/Shoes/999";
  req.version = "HTTP/1.1";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 404);
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test RETRIEVE with different entity types
TEST_F(CrudHandlerRetrieveTest, DifferentEntityTypes) {
  auto handler = create_handler("/api");

  // Create entities of different types
  HttpRequest create_shoes;
  create_shoes.method = "POST";
  create_shoes.path = "/api/Shoes";
  create_shoes.body = "{\"brand\": \"Nike\"}";
  handler->handle_request(create_shoes);

  HttpRequest create_books;
  create_books.method = "POST";
  create_books.path = "/api/Books";
  create_books.body = "{\"title\": \"1984\"}";
  handler->handle_request(create_books);

  // Retrieve Shoes/1
  HttpRequest get_shoes;
  get_shoes.method = "GET";
  get_shoes.path = "/api/Shoes/1";
  auto shoes_res = handler->handle_request(get_shoes);
  EXPECT_EQ(shoes_res->status, 200);
  EXPECT_EQ(shoes_res->body, "{\"brand\": \"Nike\"}");

  // Retrieve Books/1
  HttpRequest get_books;
  get_books.method = "GET";
  get_books.path = "/api/Books/1";
  auto books_res = handler->handle_request(get_books);
  EXPECT_EQ(books_res->status, 200);
  EXPECT_EQ(books_res->body, "{\"title\": \"1984\"}");
}

// Test RETRIEVE after multiple creates
TEST_F(CrudHandlerRetrieveTest, MultipleEntities) {
  auto handler = create_handler("/api");

  // Create multiple entities
  for (int i = 1; i <= 3; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Items";
    create_req.body = "{\"item\": " + std::to_string(i) + "}";
    handler->handle_request(create_req);
  }

  // Retrieve each one
  for (int i = 1; i <= 3; i++) {
    HttpRequest get_req;
    get_req.method = "GET";
    get_req.path = "/api/Items/" + std::to_string(i);
    auto res = handler->handle_request(get_req);
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(res->body, "{\"item\": " + std::to_string(i) + "}");
  }
}

// Test RETRIEVE with non-numeric ID
TEST_F(CrudHandlerRetrieveTest, NonNumericId) {
  auto handler = create_handler("/api");

  // Manually create a file with non-numeric name
  std::string entity_path = temp_dir.string() + "/Test";
  fs::create_directory(entity_path);
  std::ofstream(entity_path + "/abc") << "{\"data\": \"test\"}";

  HttpRequest req;
  req.method = "GET";
  req.path = "/api/Test/abc";

  auto res = handler->handle_request(req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "{\"data\": \"test\"}");
}

// UPDATE Operation Tests
// Test suite specifically for UPDATE (PUT with ID) operations
class CrudHandlerUpdateTest : public CrudHandlerTest {};

// Test UPDATE to create new entity with specific ID
TEST_F(CrudHandlerUpdateTest, CreateWithSpecificId) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "PUT";
  req.path = "/api/Shoes/42";
  req.version = "HTTP/1.1";
  req.headers["Content-Type"] = "application/json";
  req.body = "{\"brand\": \"Adidas\", \"size\": 12}";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 201); // Created
  EXPECT_TRUE(res->body.find("\"id\": 42") != std::string::npos);

  // Verify file was created
  std::string file_path = temp_dir.string() + "/Shoes/42";
  EXPECT_TRUE(fs::exists(file_path));
  EXPECT_EQ(read_file(file_path), req.body);
}

// Test UPDATE to modify existing entity
TEST_F(CrudHandlerUpdateTest, UpdateExistingEntity) {
  auto handler = create_handler("/api");

  // Create entity first
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/Shoes";
  create_req.body = "{\"brand\": \"Nike\", \"size\": 10}";
  handler->handle_request(create_req);

  // Now update it
  HttpRequest update_req;
  update_req.method = "PUT";
  update_req.path = "/api/Shoes/1";
  update_req.body = "{\"brand\": \"Adidas\", \"size\": 11}";

  auto res = handler->handle_request(update_req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200); // OK (not Created)
  EXPECT_TRUE(res->body.find("\"id\": 1") != std::string::npos);

  // Verify file was updated
  std::string file_path = temp_dir.string() + "/Shoes/1";
  EXPECT_EQ(read_file(file_path), "{\"brand\": \"Adidas\", \"size\": 11}");
}

// Test UPDATE with empty body
TEST_F(CrudHandlerUpdateTest, WithEmptyBody) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "PUT";
  req.path = "/api/Shoes/1";
  req.body = "";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400); // Bad Request
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test UPDATE without ID in path
TEST_F(CrudHandlerUpdateTest, WithoutIdInPath) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "PUT";
  req.path = "/api/Shoes";
  req.body = "{\"brand\": \"Nike\"}";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400); // Bad Request
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
  EXPECT_TRUE(res->body.find("requires an ID") != std::string::npos);
}

// Test UPDATE multiple times on same entity
TEST_F(CrudHandlerUpdateTest, MultipleUpdates) {
  auto handler = create_handler("/api");

  // Create entity
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/Counter";
  create_req.body = "{\"count\": 1}";
  handler->handle_request(create_req);

  // Update it multiple times
  for (int i = 2; i <= 5; i++) {
    HttpRequest update_req;
    update_req.method = "PUT";
    update_req.path = "/api/Counter/1";
    update_req.body = "{\"count\": " + std::to_string(i) + "}";
    auto res = handler->handle_request(update_req);
    EXPECT_EQ(res->status, 200); // Should be 200 OK, not 201
  }

  // Verify final state
  std::string file_path = temp_dir.string() + "/Counter/1";
  EXPECT_EQ(read_file(file_path), "{\"count\": 5}");
}

// Test UPDATE with different entity types
TEST_F(CrudHandlerUpdateTest, DifferentEntityTypes) {
  auto handler = create_handler("/api");

  // Update Shoes/5 (new)
  HttpRequest shoes_req;
  shoes_req.method = "PUT";
  shoes_req.path = "/api/Shoes/5";
  shoes_req.body = "{\"brand\": \"Puma\"}";
  auto shoes_res = handler->handle_request(shoes_req);
  EXPECT_EQ(shoes_res->status, 201);

  // Update Books/5 (new, separate namespace)
  HttpRequest books_req;
  books_req.method = "PUT";
  books_req.path = "/api/Books/5";
  books_req.body = "{\"title\": \"Dune\"}";
  auto books_res = handler->handle_request(books_req);
  EXPECT_EQ(books_res->status, 201);

  // Verify both exist independently
  EXPECT_TRUE(fs::exists(temp_dir / "Shoes" / "5"));
  EXPECT_TRUE(fs::exists(temp_dir / "Books" / "5"));
  EXPECT_EQ(read_file(temp_dir.string() + "/Shoes/5"), "{\"brand\": \"Puma\"}");
  EXPECT_EQ(read_file(temp_dir.string() + "/Books/5"), "{\"title\": \"Dune\"}");
}

// Test UPDATE with non-numeric ID
TEST_F(CrudHandlerUpdateTest, NonNumericId) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "PUT";
  req.path = "/api/Items/custom-id";
  req.body = "{\"custom\": true}";

  auto res = handler->handle_request(req);

  EXPECT_EQ(res->status, 201);
  EXPECT_TRUE(fs::exists(temp_dir / "Items" / "custom-id"));
}

// Test UPDATE overwrites existing data completely
TEST_F(CrudHandlerUpdateTest, OverwritesData) {
  auto handler = create_handler("/api");

  // Create with multiple fields
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/User";
  create_req.body = "{\"name\": \"John\", \"age\": 30, \"city\": \"LA\"}";
  handler->handle_request(create_req);

  // Update with fewer fields
  HttpRequest update_req;
  update_req.method = "PUT";
  update_req.path = "/api/User/1";
  update_req.body = "{\"name\": \"Jane\"}";
  auto res = handler->handle_request(update_req);
  EXPECT_EQ(res->status, 200);

  // Verify old data is completely replaced, not merged
  std::string file_path = temp_dir.string() + "/User/1";
  EXPECT_EQ(read_file(file_path), "{\"name\": \"Jane\"}");
}

// DELETE tests (generated with the help of ChatGPT. Asked "Make test cases for
// the DELETE operation in CrudHandler" and further prompted for edge cases)
class CrudHandlerDeleteTest : public CrudHandlerTest {};

// Test DELETE operation with existing entity
TEST_F(CrudHandlerDeleteTest, ExistingEntity) {
  auto handler = create_handler("/api");

  // Create an entity
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/Shoes";
  create_req.body = "{\"brand\": \"Nike\", \"size\": 10}";
  auto create_res = handler->handle_request(create_req);
  EXPECT_EQ(create_res->status, 201);

  // Verify file exists
  std::string file_path = temp_dir.string() + "/Shoes/1";
  EXPECT_TRUE(fs::exists(file_path));

  // Now delete it
  HttpRequest delete_req;
  delete_req.method = "DELETE";
  delete_req.path = "/api/Shoes/1";
  delete_req.version = "HTTP/1.1";

  auto res = handler->handle_request(delete_req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200); // 200 OK
  EXPECT_EQ(res->headers["Content-Type"], "application/json");

  // Verify file was deleted
  EXPECT_FALSE(fs::exists(file_path));
}

// Test DELETE with non-existent entity
TEST_F(CrudHandlerDeleteTest, NonExistentEntity) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "DELETE";
  req.path = "/api/Shoes/999";
  req.version = "HTTP/1.1";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 404); // Not Found
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test DELETE followed by GET (should return 404)
TEST_F(CrudHandlerDeleteTest, DeletedEntityCannotBeRetrieved) {
  auto handler = create_handler("/api");

  // Create entity
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/Books";
  create_req.body = "{\"title\": \"1984\"}";
  handler->handle_request(create_req);

  // Delete entity
  HttpRequest delete_req;
  delete_req.method = "DELETE";
  delete_req.path = "/api/Books/1";
  auto delete_res = handler->handle_request(delete_req);
  EXPECT_EQ(delete_res->status, 200);

  // Try to retrieve deleted entity
  HttpRequest get_req;
  get_req.method = "GET";
  get_req.path = "/api/Books/1";
  auto get_res = handler->handle_request(get_req);
  EXPECT_EQ(get_res->status, 404);
}

// Test DELETE multiple entities
TEST_F(CrudHandlerDeleteTest, MultipleEntities) {
  auto handler = create_handler("/api");

  // Create three entities
  for (int i = 0; i < 3; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Items";
    create_req.body = "{\"item\": " + std::to_string(i) + "}";
    handler->handle_request(create_req);
  }

  std::string items_path = temp_dir.string() + "/Items";
  EXPECT_EQ(count_files(items_path), 3);

  // Delete item 2
  HttpRequest delete_req;
  delete_req.method = "DELETE";
  delete_req.path = "/api/Items/2";
  auto res = handler->handle_request(delete_req);
  EXPECT_EQ(res->status, 200);

  // Verify only item 2 was deleted
  EXPECT_TRUE(fs::exists(items_path + "/1"));
  EXPECT_FALSE(fs::exists(items_path + "/2"));
  EXPECT_TRUE(fs::exists(items_path + "/3"));
  EXPECT_EQ(count_files(items_path), 2);
}

// Test DELETE with different entity types (separate namespaces)
TEST_F(CrudHandlerDeleteTest, DifferentEntityTypes) {
  auto handler = create_handler("/api");

  // Create Shoes/1 and Books/1
  HttpRequest create_shoes;
  create_shoes.method = "POST";
  create_shoes.path = "/api/Shoes";
  create_shoes.body = "{\"brand\": \"Nike\"}";
  handler->handle_request(create_shoes);

  HttpRequest create_books;
  create_books.method = "POST";
  create_books.path = "/api/Books";
  create_books.body = "{\"title\": \"1984\"}";
  handler->handle_request(create_books);

  // Delete Shoes/1
  HttpRequest delete_shoes;
  delete_shoes.method = "DELETE";
  delete_shoes.path = "/api/Shoes/1";
  auto shoes_res = handler->handle_request(delete_shoes);
  EXPECT_EQ(shoes_res->status, 200);

  // Verify Shoes/1 is deleted but Books/1 still exists
  EXPECT_FALSE(fs::exists(temp_dir / "Shoes" / "1"));
  EXPECT_TRUE(fs::exists(temp_dir / "Books" / "1"));
}

// Test DELETE with non-numeric ID
TEST_F(CrudHandlerDeleteTest, NonNumericId) {
  auto handler = create_handler("/api");

  // Create entity with non-numeric ID using PUT
  HttpRequest create_req;
  create_req.method = "PUT";
  create_req.path = "/api/Custom/custom-id-123";
  create_req.body = "{\"custom\": true}";
  handler->handle_request(create_req);

  std::string file_path = temp_dir.string() + "/Custom/custom-id-123";
  EXPECT_TRUE(fs::exists(file_path));

  // Delete it
  HttpRequest delete_req;
  delete_req.method = "DELETE";
  delete_req.path = "/api/Custom/custom-id-123";
  auto res = handler->handle_request(delete_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_FALSE(fs::exists(file_path));
}

// Test DELETE without ID in path (should fail)
TEST_F(CrudHandlerDeleteTest, WithoutIdInPath) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "DELETE";
  req.path = "/api/Shoes";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400); // Bad Request
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
  EXPECT_TRUE(res->body.find("requires an ID") != std::string::npos);
}

// Test DELETE from non-existent entity type
TEST_F(CrudHandlerDeleteTest, NonExistentEntityType) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "DELETE";
  req.path = "/api/NonExistentType/1";

  auto res = handler->handle_request(req);

  EXPECT_EQ(res->status, 404);
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test DELETE allows creating new entity with same ID afterward
TEST_F(CrudHandlerDeleteTest, RecreateAfterDelete) {
  auto handler = create_handler("/api");

  // Create entity
  HttpRequest create_req1;
  create_req1.method = "POST";
  create_req1.path = "/api/Recycled";
  create_req1.body = "{\"version\": 1}";
  handler->handle_request(create_req1);

  // Delete it
  HttpRequest delete_req;
  delete_req.method = "DELETE";
  delete_req.path = "/api/Recycled/1";
  auto delete_res = handler->handle_request(delete_req);
  EXPECT_EQ(delete_res->status, 200);

  // Create new entity with same ID using PUT
  HttpRequest create_req2;
  create_req2.method = "PUT";
  create_req2.path = "/api/Recycled/1";
  create_req2.body = "{\"version\": 2}";
  auto create_res = handler->handle_request(create_req2);
  EXPECT_EQ(create_res->status, 201);

  // Verify new content
  std::string file_path = temp_dir.string() + "/Recycled/1";
  EXPECT_EQ(read_file(file_path), "{\"version\": 2}");
}

// Test DELETE same entity twice (second DELETE should return 404)
TEST_F(CrudHandlerDeleteTest, DeleteTwice) {
  auto handler = create_handler("/api");

  // Create entity
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/Temp";
  create_req.body = "{\"data\": \"temp\"}";
  handler->handle_request(create_req);

  // First delete (succeeds)
  HttpRequest delete_req1;
  delete_req1.method = "DELETE";
  delete_req1.path = "/api/Temp/1";
  auto res1 = handler->handle_request(delete_req1);
  EXPECT_EQ(res1->status, 200);

  // Second delete (fails with 404)
  HttpRequest delete_req2;
  delete_req2.method = "DELETE";
  delete_req2.path = "/api/Temp/1";
  auto res2 = handler->handle_request(delete_req2);
  EXPECT_EQ(res2->status, 404);
}

// LIST Operation Tests (generated with the help of ChatGPT. Asked "Make test
// cases for the LIST operation in CrudHandler" and further prompted for edge
// cases)
class CrudHandlerListTest : public CrudHandlerTest {};

// Test LIST with non-existent entity type (should return empty array)
TEST_F(CrudHandlerListTest, NonExistentEntityType) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "GET";
  req.path = "/api/NonExistent";
  req.version = "HTTP/1.1";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->headers["Content-Type"], "application/json");
  EXPECT_EQ(res->body, "[]");
}

// Test LIST with single entity
TEST_F(CrudHandlerListTest, SingleEntity) {
  auto handler = create_handler("/api");

  // Create one entity
  HttpRequest create_req;
  create_req.method = "POST";
  create_req.path = "/api/Shoes";
  create_req.body = "{\"brand\": \"Nike\"}";
  handler->handle_request(create_req);

  // List entities
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Shoes";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[1]");
}

// Test LIST with multiple numeric entities (should be sorted)
TEST_F(CrudHandlerListTest, MultipleNumericEntities) {
  auto handler = create_handler("/api");

  // Create multiple entities
  for (int i = 0; i < 5; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Books";
    create_req.body = "{\"title\": \"Book" + std::to_string(i) + "\"}";
    handler->handle_request(create_req);
  }

  // List entities
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Books";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[1, 2, 3, 4, 5]");
}

// Test LIST with gaps in IDs (deleted entities)
TEST_F(CrudHandlerListTest, WithGapsInIds) {
  auto handler = create_handler("/api");

  // Create entities 1, 2, 3, 4, 5
  for (int i = 0; i < 5; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Items";
    create_req.body = "{\"item\": " + std::to_string(i) + "}";
    handler->handle_request(create_req);
  }

  // Delete entities 2 and 4
  HttpRequest delete_req1;
  delete_req1.method = "DELETE";
  delete_req1.path = "/api/Items/2";
  handler->handle_request(delete_req1);

  HttpRequest delete_req2;
  delete_req2.method = "DELETE";
  delete_req2.path = "/api/Items/4";
  handler->handle_request(delete_req2);

  // List should return [1, 3, 5]
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Items";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[1, 3, 5]");
}

// Test LIST with non-numeric IDs
TEST_F(CrudHandlerListTest, NonNumericIds) {
  auto handler = create_handler("/api");

  // Create entities with non-numeric IDs using PUT
  std::vector<std::string> ids = {"alpha", "beta", "gamma", "delta"};
  for (const auto &id : ids) {
    HttpRequest create_req;
    create_req.method = "PUT";
    create_req.path = "/api/Custom/" + id;
    create_req.body = "{\"id\": \"" + id + "\"}";
    handler->handle_request(create_req);
  }

  // List entities (should be alphabetically sorted)
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Custom";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[\"alpha\", \"beta\", \"delta\", \"gamma\"]");
}

// Test LIST with mixed numeric and non-numeric IDs
TEST_F(CrudHandlerListTest, MixedIds) {
  auto handler = create_handler("/api");

  // Create mix of numeric and non-numeric IDs
  HttpRequest req1;
  req1.method = "PUT";
  req1.path = "/api/Mixed/10";
  req1.body = "{\"data\": \"ten\"}";
  handler->handle_request(req1);

  HttpRequest req2;
  req2.method = "PUT";
  req2.path = "/api/Mixed/abc";
  req2.body = "{\"data\": \"abc\"}";
  handler->handle_request(req2);

  HttpRequest req3;
  req3.method = "PUT";
  req3.path = "/api/Mixed/5";
  req3.body = "{\"data\": \"five\"}";
  handler->handle_request(req3);

  HttpRequest req4;
  req4.method = "PUT";
  req4.path = "/api/Mixed/xyz";
  req4.body = "{\"data\": \"xyz\"}";
  handler->handle_request(req4);

  // List entities
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Mixed";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  // Should have numeric IDs first (sorted numerically), then string IDs (sorted
  // alphabetically) The implementation sorts with numeric comparison priority
  EXPECT_TRUE(res->body.find("5") != std::string::npos);
  EXPECT_TRUE(res->body.find("10") != std::string::npos);
  EXPECT_TRUE(res->body.find("\"abc\"") != std::string::npos);
  EXPECT_TRUE(res->body.find("\"xyz\"") != std::string::npos);
}

// Test LIST with different entity types independently
TEST_F(CrudHandlerListTest, DifferentEntityTypes) {
  auto handler = create_handler("/api");

  // Create Shoes entities
  for (int i = 0; i < 3; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Shoes";
    create_req.body = "{\"shoe\": " + std::to_string(i) + "}";
    handler->handle_request(create_req);
  }

  // Create Books entities
  for (int i = 0; i < 5; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Books";
    create_req.body = "{\"book\": " + std::to_string(i) + "}";
    handler->handle_request(create_req);
  }

  // List Shoes (should have 3)
  HttpRequest list_shoes;
  list_shoes.method = "GET";
  list_shoes.path = "/api/Shoes";
  auto shoes_res = handler->handle_request(list_shoes);
  EXPECT_EQ(shoes_res->status, 200);
  EXPECT_EQ(shoes_res->body, "[1, 2, 3]");

  // List Books (should have 5)
  HttpRequest list_books;
  list_books.method = "GET";
  list_books.path = "/api/Books";
  auto books_res = handler->handle_request(list_books);
  EXPECT_EQ(books_res->status, 200);
  EXPECT_EQ(books_res->body, "[1, 2, 3, 4, 5]");
}

// Test LIST with empty directory (directory exists but no files)
TEST_F(CrudHandlerListTest, EmptyDirectory) {
  auto handler = create_handler("/api");

  // Manually create an empty directory
  std::string entity_path = temp_dir.string() + "/Empty";
  fs::create_directory(entity_path);

  // List should return empty array
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Empty";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[]");
}

// Test LIST after all entities are deleted
TEST_F(CrudHandlerListTest, AfterAllDeleted) {
  auto handler = create_handler("/api");

  // Create entities
  for (int i = 0; i < 3; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Temp";
    create_req.body = "{\"data\": " + std::to_string(i) + "}";
    handler->handle_request(create_req);
  }

  // Delete all entities
  for (int i = 1; i <= 3; i++) {
    HttpRequest delete_req;
    delete_req.method = "DELETE";
    delete_req.path = "/api/Temp/" + std::to_string(i);
    handler->handle_request(delete_req);
  }

  // List should return empty array
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Temp";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[]");
}

// Test LIST with large number of IDs
TEST_F(CrudHandlerListTest, LargeNumberOfEntities) {
  auto handler = create_handler("/api");

  // Create 20 entities
  for (int i = 0; i < 20; i++) {
    HttpRequest create_req;
    create_req.method = "POST";
    create_req.path = "/api/Many";
    create_req.body = "{\"index\": " + std::to_string(i) + "}";
    handler->handle_request(create_req);
  }

  // List entities
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Many";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  // Verify it's a valid array with 20 elements
  EXPECT_TRUE(res->body.find("[1,") != std::string::npos);
  EXPECT_TRUE(res->body.find("20]") != std::string::npos);

  // Count commas (should be 19 for 20 elements)
  int comma_count = std::count(res->body.begin(), res->body.end(), ',');
  EXPECT_EQ(comma_count, 19);
}

// Test LIST numeric sorting order (e.g., 2 < 10, not "10" < "2")
TEST_F(CrudHandlerListTest, NumericSortingOrder) {
  auto handler = create_handler("/api");

  // Create entities in non-sequential order with IDs like 2, 10, 1, 20
  std::vector<int> ids = {10, 2, 20, 1, 15, 5};
  for (int id : ids) {
    HttpRequest create_req;
    create_req.method = "PUT";
    create_req.path = "/api/Sorted/" + std::to_string(id);
    create_req.body = "{\"id\": " + std::to_string(id) + "}";
    handler->handle_request(create_req);
  }

  // List should be numerically sorted: [1, 2, 5, 10, 15, 20]
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Sorted";

  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_EQ(res->body, "[1, 2, 5, 10, 15, 20]");
}

// Full lifecycle with LIST
TEST_F(CrudHandlerListTest, FullLifecycleIntegration) {
  auto handler = create_handler("/api");

  // Initially should be empty
  HttpRequest list_req1;
  list_req1.method = "GET";
  list_req1.path = "/api/Products";
  auto res1 = handler->handle_request(list_req1);
  EXPECT_EQ(res1->body, "[]");

  // Create some entities
  HttpRequest create_req1;
  create_req1.method = "POST";
  create_req1.path = "/api/Products";
  create_req1.body = "{\"name\": \"Product1\"}";
  handler->handle_request(create_req1);

  HttpRequest create_req2;
  create_req2.method = "POST";
  create_req2.path = "/api/Products";
  create_req2.body = "{\"name\": \"Product2\"}";
  handler->handle_request(create_req2);

  // List should show [1, 2]
  HttpRequest list_req2;
  list_req2.method = "GET";
  list_req2.path = "/api/Products";
  auto res2 = handler->handle_request(list_req2);
  EXPECT_EQ(res2->body, "[1, 2]");

  // Delete one entity
  HttpRequest delete_req;
  delete_req.method = "DELETE";
  delete_req.path = "/api/Products/1";
  handler->handle_request(delete_req);

  // List should show [2]
  HttpRequest list_req3;
  list_req3.method = "GET";
  list_req3.path = "/api/Products";
  auto res3 = handler->handle_request(list_req3);
  EXPECT_EQ(res3->body, "[2]");

  // Update/create entity with specific ID
  HttpRequest update_req;
  update_req.method = "PUT";
  update_req.path = "/api/Products/5";
  update_req.body = "{\"name\": \"Product5\"}";
  handler->handle_request(update_req);

  // List should show [2, 5]
  HttpRequest list_req4;
  list_req4.method = "GET";
  list_req4.path = "/api/Products";
  auto res4 = handler->handle_request(list_req4);
  EXPECT_EQ(res4->body, "[2, 5]");
}

// Test LIST when entity path is a file instead of directory
TEST_F(CrudHandlerListTest, EntityPathIsFileNotDirectory) {
  auto handler = create_handler("/api");

  // Create a file at the entity path location
  std::string file_path = temp_dir.string() + "/BadEntity";
  std::ofstream file(file_path);
  file << "This is a file, not a directory";
  file.close();

  // Try to list - should return error
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/BadEntity";
  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 500);
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
  EXPECT_TRUE(res->body.find("Invalid entity storage") != std::string::npos);

  // Cleanup
  fs::remove(file_path);
}

// Test LIST with out-of-range numeric ID (covers catch block)
TEST_F(CrudHandlerListTest, OutOfRangeNumericId) {
  auto handler = create_handler("/api");

  // Create entity with ID that exceeds int range
  std::string huge_id = "99999999999999999999";
  HttpRequest create_req;
  create_req.method = "PUT";
  create_req.path = "/api/Huge/" + huge_id;
  create_req.body = "{\"data\": \"test\"}";
  handler->handle_request(create_req);

  // List should treat it as string (with quotes) since it's out of range
  HttpRequest list_req;
  list_req.method = "GET";
  list_req.path = "/api/Huge";
  auto res = handler->handle_request(list_req);

  EXPECT_EQ(res->status, 200);
  EXPECT_TRUE(res->body.find("\"" + huge_id + "\"") != std::string::npos);
}

// General Handler Tests

// Test invalid path format
TEST_F(CrudHandlerTest, InvalidPathFormat) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/";
  req.body = "{\"data\": \"test\"}";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400);
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test path that doesn't match location prefix
TEST_F(CrudHandlerTest, PathDoesNotMatchPrefix) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "POST";
  req.path = "/other/Shoes";
  req.body = "{\"brand\": \"Nike\"}";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400);
}

// Test CREATE with various data formats (not just JSON)
TEST_F(CrudHandlerCreateTest, WithVariousDataFormats) {
  auto handler = create_handler("/api");

  // Plain text
  HttpRequest req1;
  req1.method = "POST";
  req1.path = "/api/Notes";
  req1.body = "This is a plain text note";

  auto res1 = handler->handle_request(req1);
  EXPECT_EQ(res1->status, 201);

  // JSON
  HttpRequest req2;
  req2.method = "POST";
  req2.path = "/api/Notes";
  req2.body = "{\"note\": \"This is JSON\"}";

  auto res2 = handler->handle_request(req2);
  EXPECT_EQ(res2->status, 201);

  // Verify both files exist with correct content
  std::string notes_path = temp_dir.string() + "/Notes";
  EXPECT_EQ(read_file(notes_path + "/1"), "This is a plain text note");
  EXPECT_EQ(read_file(notes_path + "/2"), "{\"note\": \"This is JSON\"}");
}

// Test DELETE method
TEST_F(CrudHandlerTest, DeleteMissingEntity) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "DELETE";
  req.path = "/api/Shoes/1";
  req.version = "HTTP/1.1";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 404);
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test unsupported HTTP methods return 405 Method Not Allowed
TEST_F(CrudHandlerTest, UnsupportedMethods) {
  auto handler = create_handler("/api");

  std::vector<std::string> methods = {"PATCH", "HEAD", "OPTIONS", "TRACE"};

  for (const auto &method : methods) {
    HttpRequest req;
    req.method = method;
    req.path = "/api/Shoes/1";
    req.version = "HTTP/1.1";

    auto res = handler->handle_request(req);

    EXPECT_NE(res, nullptr) << "Failed for method " << method;
    EXPECT_EQ(res->status, 405)
        << "Wrong status for method " << method; // Method Not Allowed
    EXPECT_TRUE(res->body.find("not allowed") != std::string::npos)
        << "Wrong body for method " << method;
  }
}

// Test CrudHandlerFactory with config
TEST_F(CrudHandlerTest, FactoryCreatesHandler) {
  CrudHandlerFactory factory("/api", temp_dir.string());
  auto handler = factory.create();

  EXPECT_NE(handler, nullptr);

  // Test that the handler works
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/TestEntity";
  req.body = "{\"test\": \"data\"}";

  auto res = handler->handle_request(req);
  EXPECT_EQ(res->status, 201);
}

// Test factory with different data_path
TEST_F(CrudHandlerTest, FactoryWithCustomDataPath) {
  std::string custom_path = "/tmp/custom_crud_data";
  CrudHandlerFactory factory("/api", custom_path);
  auto handler = factory.create();

  EXPECT_NE(handler, nullptr);
  // Handler should be created with custom data_path
}

// Test CREATE with long entity name
TEST_F(CrudHandlerCreateTest, WithLongEntityName) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/VeryLongEntityNameThatShouldStillWork";
  req.body = "{\"data\": \"test\"}";

  auto res = handler->handle_request(req);

  EXPECT_EQ(res->status, 201);
  EXPECT_TRUE(fs::exists(temp_dir / "VeryLongEntityNameThatShouldStillWork"));
}

// Test CREATE increments IDs correctly even with gaps
TEST_F(CrudHandlerCreateTest, IncrementIdWithGaps) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/Items";

  // Manually create files with gaps (1, 3, 5)
  fs::create_directory(entity_path);
  std::ofstream(entity_path + "/1") << "item1";
  std::ofstream(entity_path + "/3") << "item3";
  std::ofstream(entity_path + "/5") << "item5";

  // Create new item - should get ID 6 (max + 1)
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/Items";
  req.body = "{\"data\": \"new item\"}";

  auto res = handler->handle_request(req);

  EXPECT_EQ(res->status, 201);
  EXPECT_TRUE(res->body.find("\"id\": 6") != std::string::npos);
  EXPECT_TRUE(fs::exists(entity_path + "/6"));
}

// Test CREATE with non-numeric files in directory (should skip them)
TEST_F(CrudHandlerCreateTest, WithNonNumericFilesInDirectory) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/Mixed";

  // Manually create files with both numeric and non-numeric names
  fs::create_directory(entity_path);
  std::ofstream(entity_path + "/1") << "item1";
  std::ofstream(entity_path + "/5") << "item5";
  std::ofstream(entity_path + "/readme.txt") << "readme";
  std::ofstream(entity_path + "/data.json") << "data";

  // Create new item - should get ID 6 (max numeric ID + 1)
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/Mixed";
  req.body = "{\"data\": \"new item\"}";

  auto res = handler->handle_request(req);

  EXPECT_EQ(res->status, 201);
  EXPECT_TRUE(res->body.find("\"id\": 6") != std::string::npos);
}

// Test path with multiple slashes (invalid)
TEST_F(CrudHandlerTest, PathWithMultipleSlashes) {
  auto handler = create_handler("/api");
  HttpRequest req;
  req.method = "GET";
  req.path = "/api/Shoes/1/extra";
  req.version = "HTTP/1.1";

  auto res = handler->handle_request(req);

  EXPECT_NE(res, nullptr);
  EXPECT_EQ(res->status, 400);
  EXPECT_TRUE(res->body.find("error") != std::string::npos);
}

// Test CREATE with permission denied scenario
TEST_F(CrudHandlerCreateTest, WithPermissionDenied) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/ReadOnly";

  // Create directory and make it read-only
  fs::create_directory(entity_path);
  fs::permissions(entity_path, fs::perms::owner_read | fs::perms::owner_exec,
                  fs::perm_options::replace);

  HttpRequest req;
  req.method = "POST";
  req.path = "/api/ReadOnly";
  req.body = "{\"data\": \"test\"}";

  auto res = handler->handle_request(req);

  // Root user can bypass permissions, so check UID
  if (getuid() == 0) {
    // Running as root - operation succeeds despite permissions
    EXPECT_EQ(res->status, 201);
  } else {
    // Running as non-root - should fail with internal server error
    EXPECT_EQ(res->status, 500);
    EXPECT_TRUE(res->body.find("error") != std::string::npos);
  }

  // Restore permissions for cleanup
  fs::permissions(entity_path,
                  fs::perms::owner_all | fs::perms::group_all |
                      fs::perms::others_all,
                  fs::perm_options::replace);
}

// Test RETRIEVE with permission denied scenario
TEST_F(CrudHandlerRetrieveTest, WithPermissionDenied) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/Restricted";
  fs::create_directory(entity_path);

  // Create a file
  std::string file_path = entity_path + "/1";
  std::ofstream file(file_path);
  file << "{\"data\": \"secret\"}";
  file.close();

  // Make file unreadable
  fs::permissions(file_path, fs::perms::none, fs::perm_options::replace);

  HttpRequest req;
  req.method = "GET";
  req.path = "/api/Restricted/1";

  auto res = handler->handle_request(req);

  // Root user can bypass permissions, so check UID
  if (getuid() == 0) {
    // Running as root - operation succeeds despite permissions
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(res->body, "{\"data\": \"secret\"}");
  } else {
    // Running as non-root - should fail with internal server error
    EXPECT_EQ(res->status, 500);
    EXPECT_TRUE(res->body.find("error") != std::string::npos);
  }

  // Restore permissions for cleanup
  fs::permissions(file_path, fs::perms::owner_all, fs::perm_options::replace);
}

// Test UPDATE with permission denied scenario
TEST_F(CrudHandlerUpdateTest, WithPermissionDenied) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/Locked";

  // Create directory and make it read-only
  fs::create_directory(entity_path);
  fs::permissions(entity_path, fs::perms::owner_read | fs::perms::owner_exec,
                  fs::perm_options::replace);

  HttpRequest req;
  req.method = "PUT";
  req.path = "/api/Locked/1";
  req.body = "{\"data\": \"test\"}";

  auto res = handler->handle_request(req);

  // Root user can bypass permissions, so check UID
  if (getuid() == 0) {
    // Running as root - operation succeeds despite permissions
    EXPECT_EQ(res->status, 201);
  } else {
    // Running as non-root - should fail with internal server error
    EXPECT_EQ(res->status, 500);
    EXPECT_TRUE(res->body.find("error") != std::string::npos);
  }

  // Restore permissions for cleanup
  fs::permissions(entity_path,
                  fs::perms::owner_all | fs::perms::group_all |
                      fs::perms::others_all,
                  fs::perm_options::replace);
}

// Test DELETE with permission denied scenario
TEST_F(CrudHandlerDeleteTest, WithPermissionDenied) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/Protected";
  fs::create_directory(entity_path);

  // Create a file
  std::string file_path = entity_path + "/1";
  std::ofstream file(file_path);
  file << "{\"data\": \"protected\"}";
  file.close();

  // Make directory read-only (can't delete files in it)
  fs::permissions(entity_path, fs::perms::owner_read | fs::perms::owner_exec,
                  fs::perm_options::replace);

  HttpRequest req;
  req.method = "DELETE";
  req.path = "/api/Protected/1";

  auto res = handler->handle_request(req);

  // Should fail with internal server error or might succeed depending on OS
  // Just verify it doesn't crash
  EXPECT_NE(res, nullptr);

  // Restore permissions for cleanup
  fs::permissions(entity_path,
                  fs::perms::owner_all | fs::perms::group_all |
                      fs::perms::others_all,
                  fs::perm_options::replace);
}

// Test LIST with permission denied scenario (directory not readable)
TEST_F(CrudHandlerListTest, WithPermissionDenied) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/Hidden";
  fs::create_directory(entity_path);

  // Create some files
  std::ofstream(entity_path + "/1") << "data1";
  std::ofstream(entity_path + "/2") << "data2";

  // Make directory not readable/listable
  fs::permissions(entity_path, fs::perms::owner_write,
                  fs::perm_options::replace);

  HttpRequest req;
  req.method = "GET";
  req.path = "/api/Hidden";

  auto res = handler->handle_request(req);

  // Root user can bypass permissions, so check UID
  if (getuid() == 0) {
    // Running as root - operation succeeds despite permissions
    EXPECT_EQ(res->status, 200);
    EXPECT_EQ(res->body, "[1, 2]");
  } else {
    // Running as non-root - should fail with internal server error
    EXPECT_EQ(res->status, 500);
    EXPECT_TRUE(res->body.find("error") != std::string::npos);
  }

  // Restore permissions for cleanup
  fs::permissions(entity_path,
                  fs::perms::owner_all | fs::perms::group_all |
                      fs::perms::others_all,
                  fs::perm_options::replace);
}

// Test CREATE when parent directory creation fails (nested path)
TEST_F(CrudHandlerCreateTest, DirectoryCreationFailure) {
  auto handler = create_handler("/api");

  // Create a file where we would want a directory
  std::string blocking_file = temp_dir.string() + "/BlockingFile";
  std::ofstream file(blocking_file);
  file << "blocking";
  file.close();

  // Try to create entity under the blocking file (should fail)
  HttpRequest req;
  req.method = "POST";
  req.path = "/api/BlockingFile";
  req.body = "{\"data\": \"test\"}";

  auto res = handler->handle_request(req);

  // Will fail because a file exists with that name
  EXPECT_NE(res, nullptr);
  // The result depends on filesystem behavior
}

// Test LIST with subdirectories (should only count files)
TEST_F(CrudHandlerListTest, WithSubdirectories) {
  auto handler = create_handler("/api");
  std::string entity_path = temp_dir.string() + "/WithDirs";
  fs::create_directory(entity_path);

  // Create some files and subdirectories
  std::ofstream(entity_path + "/1") << "file1";
  std::ofstream(entity_path + "/2") << "file2";
  fs::create_directory(entity_path + "/subdir");
  std::ofstream(entity_path + "/3") << "file3";

  HttpRequest req;
  req.method = "GET";
  req.path = "/api/WithDirs";

  auto res = handler->handle_request(req);

  EXPECT_EQ(res->status, 200);
  // Should list only files, not subdirectories
  EXPECT_EQ(res->body, "[1, 2, 3]");
}
