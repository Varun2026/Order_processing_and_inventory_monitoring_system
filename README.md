# Tests

No test framework is wired in yet. Suggested approach:

- Use [Catch2](https://github.com/catchorg/Catch2) (single header) or GoogleTest.
- Prioritize testing:
  - `OrderQueue` push/pop/shutdown behavior under concurrent producers/consumers.
  - `InventoryManager::checkAndDeduct` for race conditions (spin up N threads
    deducting from the same item concurrently and assert stock never goes negative).
  - `RBACManager::authorize` for every (role, action) combination.
- For DAO-level tests, point `db_config.ini` at a disposable test schema
  rather than mocking MySQL — the queries are simple enough that an
  integration test against a real (test) database is more valuable here.
