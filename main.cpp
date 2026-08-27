#include <iostream>
#include <vector>
#include <string>

#include "Config.h"
#include "ConnectionPool.h"
#include "DatabaseDAO.h"
#include "RBACManager.h"
#include "InventoryManager.h"
#include "OrderManager.h"
#include "ReportGenerator.h"
#include "OrderQueue.h"
#include "ThreadPool.h"
#include "CLIHandler.h"

// Entry point. Wires every module together:
//   CLI -> RBAC -> (OrderQueue -> ThreadPool -> OrderManager/InventoryManager) -> DatabaseDAO -> MySQL
//
// Usage examples (after building, see README.md):
//   ./engine --user alice order add --item 101 --qty 5
//   ./engine --user bob inventory update --item 101 --stock 50
//   ./engine --user carol report generate --from 2026-08-01 --to 2026-08-31 --out reports/august.csv
int main(int argc, char* argv[]) {
    // 1. Load DB configuration
    Config config = Config::load("config/db_config.ini");
    std::string host   = config.get("host", "127.0.0.1");
    int port            = config.getInt("port", 33060); // X DevAPI default port
    std::string user    = config.get("user", "root");
    std::string password= config.get("password", "");
    std::string schema  = config.get("schema", "order_processing_system");
    int poolSize         = config.getInt("pool_size", 8);
    int threadPoolSize   = config.getInt("thread_pool_size", 4);

    try {
        // 2. Set up persistence layer
        ConnectionPool pool(host, port, user, password, schema, poolSize);
        DatabaseDAO dao(pool);

        // 3. Set up business logic layer
        InventoryManager inventory(dao);
        OrderManager orderManager(dao, inventory);
        ReportGenerator reportGenerator(dao);
        RBACManager rbac(dao);

        // 4. Set up concurrency layer: queue + thread pool of workers.
        //    Each worker simply calls OrderManager::processOrder for every
        //    order it pops off the queue.
        OrderQueue orderQueue;
        ThreadPool threadPool(orderQueue, [&orderManager](const Order& order) {
            orderManager.processOrder(order);
        });
        threadPool.start(threadPoolSize);

        // 5. Set up CLI layer and dispatch the command the user typed.
        CLIHandler cli(rbac, orderManager, inventory, reportGenerator, orderQueue);

        std::vector<std::string> args(argv + 1, argv + argc);
        int exitCode = cli.dispatch(args);

        // 6. Give in-flight orders a moment to be picked up before shutting
        //    down the pool. In a long-running service this main() would
        //    instead loop / listen for a shutdown signal; for a CLI tool we
        //    drain the queue and stop.
        while (orderQueue.size() > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        threadPool.stop();

        return exitCode;

    } catch (const mysqlx::Error& e) {
        std::cerr << "Database error: " << e.what() << "\n";
        return 3;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << "\n";
        return 3;
    }
}
