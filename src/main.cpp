#include "core/Engine.hpp"
#include "persistence/CsvStorage.hpp"
#include "presentation/CliApp.hpp"
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace {

bool fileExists(const std::string& path) {
    std::ifstream ifs(path);
    return ifs.good();
}

} // namespace

int main() {
    const std::string kProductsCsvPath = "data_products.csv";
    const std::string kOrdersCsvPath = "data_orders.csv";

    Engine engine;

    std::vector<Product> initialProducts;
    if (fileExists(kProductsCsvPath) &&
        CsvStorage::loadProducts(kProductsCsvPath, initialProducts) &&
        !initialProducts.empty()) {
        std::cout << "[Khoi dong] Da nap " << initialProducts.size()
                  << " san pham tu " << kProductsCsvPath << ".\n";
    } else {
        initialProducts = CsvStorage::generateMockProducts(30);
        std::cout << "[Khoi dong] Chua co " << kProductsCsvPath
                  << ", da sinh 30 san pham mau.\n";
    }
    engine.bulkLoadProducts(initialProducts);

    std::vector<Order> initialOrders;
    if (fileExists(kOrdersCsvPath) &&
        CsvStorage::loadOrders(kOrdersCsvPath, initialOrders)) {
        engine.bulkLoadOrders(initialOrders);
        std::cout << "[Khoi dong] Da nap " << initialOrders.size()
                  << " don hang tu " << kOrdersCsvPath << ".\n";
    }

    CliApp app(engine, kProductsCsvPath, kOrdersCsvPath);
    app.run();
    return 0;
}
