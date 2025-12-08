#!/usr/bin/env python3
import os
import sys
import requests
import shutil

TARGET_HOST = os.environ.get("SERVER_HOST", "localhost")
BASE_URL = f"http://{TARGET_HOST}:8080/api"
DATA_PATH = "/tmp/crud"
ENTITY = "Shoes"

TEST_COUNT = 0
PASS_COUNT = 0

def run_test(test_func):
    """decorator to run a test and count results"""
    def wrapper(*args, **kwargs):
        global TEST_COUNT, PASS_COUNT
        TEST_COUNT += 1
        print(f"--- CURRENT TEST: {test_func.__name__} ---")
        try:
            test_func(*args, **kwargs)
            print(f"--- PASS: {test_func.__name__} ---")
            PASS_COUNT += 1
        except Exception as e:
            print(f"--- FAIL: {test_func.__name__} ---")
            print(f"    ERROR: {e}")
        finally:
            print("")
    # return the wrapper function, which will be called later
    return wrapper

def cleanup():
    """cleans up the test data directory"""
    entity_path = os.path.join(DATA_PATH, ENTITY)
    print(f"Cleaning up test data directory: {entity_path}")
    if os.path.exists(entity_path):
        shutil.rmtree(entity_path)
    os.makedirs(entity_path, exist_ok=True)

@run_test
def test_full_crud_cycle():
    """tests Create, Retrieve, Delete, and verifies each step"""
    cleanup()
    
    # 1. create
    print("Step 1: Creating a new entity...")
    create_payload = {"brand": "beaver-brand", "size": 10}
    res = requests.post(f"{BASE_URL}/{ENTITY}", json=create_payload)
    assert res.status_code == 201, f"Create failed with status {res.status_code}, expected 201"
    
    entity_id = res.json().get("id")
    assert entity_id is not None, f"Failed to get ID from creation response: {res.text}"
    print(f"Entity created with ID: {entity_id}")

    # 2: retrieve and Verify
    print(f"Step 2: Retrieving entity {entity_id} and verifying content...")
    res = requests.get(f"{BASE_URL}/{ENTITY}/{entity_id}")
    assert res.status_code == 200, f"Retrieve failed with status {res.status_code}"
    
    retrieved_data = res.json()
    assert retrieved_data == create_payload, f"Verification failed. Expected {create_payload}, got {retrieved_data}"
    print("Entity content verified.")

    #3. delete
    print(f"Step 3: Deleting entity {entity_id}...")
    res = requests.delete(f"{BASE_URL}/{ENTITY}/{entity_id}")
    assert res.status_code == 200, f"Delete failed with status {res.status_code}"
    print("Entity deleted.")

    #4. verify Deletion
    print(f"Step 4: Verifying entity {entity_id} is no longer retrievable...")
    res = requests.get(f"{BASE_URL}/{ENTITY}/{entity_id}")
    assert res.status_code == 404, f"Verification of delete failed. Expected 404, got {res.status_code}"
    print("Verified entity is gone.")

@run_test
def test_list_entities():
    """tests the LIST functionality"""
    cleanup()
    print("Creating 3 entities for list test...")
    requests.post(f"{BASE_URL}/{ENTITY}", json={"a": 1})
    requests.post(f"{BASE_URL}/{ENTITY}", json={"b": 2})
    requests.post(f"{BASE_URL}/{ENTITY}", json={"c": 3})

    res = requests.get(f"{BASE_URL}/{ENTITY}")
    assert res.status_code == 200, f"List request failed with status {res.status_code}"
    
    id_list = res.json()
    print(f"List response: {id_list}")
    expected_list = [1, 2, 3]
    assert id_list == expected_list, f"List verification failed. Expected {expected_list}, got {id_list}"

def main():
    """main function to run all integration tests"""
    print("Starting CRUD API Integration Test...")

    # pre-flight check: ensure the server is running
    try:
        requests.get(f"http://{TARGET_HOST}:8080/", timeout=2)
    except requests.exceptions.ConnectionError:
        print(f"\nError: Could not connect to the server at http://{TARGET_HOST}:8080.", file=sys.stderr)
        print("Please ensure the webserver is running before executing this script.", file=sys.stderr)
        sys.exit(1)

    test_full_crud_cycle()
    test_list_entities()

    print(f"Test summary: {PASS_COUNT} / {TEST_COUNT} tests passed.")
    sys.exit(0 if PASS_COUNT == TEST_COUNT else 1)

if __name__ == "__main__":
    main()