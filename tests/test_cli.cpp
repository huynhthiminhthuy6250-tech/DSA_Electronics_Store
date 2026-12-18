#include "presentation/CliApp.hpp"
#include "persistence/CsvStorage.hpp"
#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

// Kho tam chi phuc vu test giao dien CliApp khi chua co src/core/*.cpp
namespace {
std::vector<Product> gProducts;
std::vector<Order> gOrders;
std::string gLastAction;
} // namespace
// Stub ham tao / ham huy cho cac cau truc con khi chua co src/core/*.cpp
HashTable::HashTable(size_t) {}
HashTable::~HashTable() {}
Trie::Trie() {}
Trie::~Trie() {}
UndoStack::UndoStack(size_t) {}
void Engine::bulkLoadProducts(const std::vector<Product>& products) { gProducts = products; }
void Engine::bulkLoadOrders(const std::vector<Order>& orders) { gOrders = orders; }

bool Engine::addProduct(const Product& product, bool recordUndo) {
    for (const auto& p : gProducts) {
        if (p.sku == product.sku) return false;
    }
    gProducts.push_back(product);
    if (recordUndo) gLastAction = "Them san pham " + product.sku;
    return true;
}

const Product* Engine::getProductBySku(const std::string& sku) const {
    for (const auto& p : gProducts) {
        if (p.sku == sku) return &p;
    }
    return nullptr;
}

bool Engine::updateProductPrice(const std::string& sku, long long newPrice, bool recordUndo) {
    for (auto& p : gProducts) {
        if (p.sku == sku) {
            p.price = newPrice;
            if (recordUndo) gLastAction = "Doi gia " + sku;
            return true;
        }
    }
    return false;
}

bool Engine::updateProductStock(const std::string& sku, int deltaStock, bool recordUndo) {
    for (auto& p : gProducts) {
        if (p.sku == sku) {
            if (p.stock + deltaStock < 0) return false;
            p.stock += deltaStock;
            if (recordUndo) gLastAction = "Doi ton kho " + sku;
            return true;
        }
    }
    return false;
}

bool Engine::removeProduct(const std::string& sku, bool recordUndo) {
    for (auto it = gProducts.begin(); it != gProducts.end(); ++it) {
        if (it->sku == sku) {
            gProducts.erase(it);
            if (recordUndo) gLastAction = "Xoa san pham " + sku;
            return true;
        }
    }
    return false;
}

std::vector<Product> Engine::filterByPriceRange(long long minPrice, long long maxPrice) const {
    std::vector<Product> res;
    for (const auto& p : gProducts) {
        if (p.price >= minPrice && p.price <= maxPrice) res.push_back(p);
    }
    return res;
}

std::vector<Product> Engine::autocompleteByName(const std::string& prefix, size_t limit) const {
    std::vector<Product> res;
    for (const auto& p : gProducts) {
        if (p.name.rfind(prefix, 0) == 0) {
            res.push_back(p);
            if (res.size() >= limit) break;
        }
    }
    return res;
}

bool Engine::createOrder(const Order& order) {
    for (const auto& o : gOrders) {
        if (o.orderId == order.orderId) return false;
    }
    if (getProductBySku(order.sku) == nullptr) return false;
    gOrders.push_back(order);
    return true;
}

bool Engine::processNextOrder(Order& outOrder) {
    int bestIdx = -1;
    for (size_t i = 0; i < gOrders.size(); ++i) {
        if (gOrders[i].status != OrderStatus::PENDING) continue;
        if (bestIdx == -1 || gOrders[i].priority > gOrders[bestIdx].priority) {
            bestIdx = static_cast<int>(i);
        }
    }
    if (bestIdx == -1) return false;
    gOrders[bestIdx].status = OrderStatus::PROCESSED;
    outOrder = gOrders[bestIdx];
    return true;
}

const Order* Engine::findOrder(const std::string& orderId) const {
    for (const auto& o : gOrders) {
        if (o.orderId == orderId) return &o;
    }
    return nullptr;
}

bool Engine::cancelOrder(const std::string& orderId) {
    for (auto& o : gOrders) {
        if (o.orderId == orderId && o.status == OrderStatus::PENDING) {
            o.status = OrderStatus::CANCELLED;
            return true;
        }
    }
    return false;
}

bool Engine::upgradeOrderPriority(const std::string& orderId, int newPriority) {
    for (auto& o : gOrders) {
        if (o.orderId == orderId && o.status == OrderStatus::PENDING) {
            o.priority = newPriority;
            return true;
        }
    }
    return false;
}

bool Engine::undoLastProductAction(std::string& outMessage) {
    if (gLastAction.empty()) return false;
    outMessage = gLastAction + " (stub)";
    gLastAction.clear();
    return true;
}

std::vector<Product> Engine::exportAllProducts() const { return gProducts; }
std::vector<Order> Engine::exportAllOrders() const { return gOrders; }

int main() {
    Engine engine;
    // Nap san 20 san pham gia lap tu Goi 1 de bam thu ngay
    engine.bulkLoadProducts(CsvStorage::generateMockProducts(20));

    CliApp app(engine, "temp_cli_products.csv", "temp_cli_orders.csv");
    app.run();
    return 0;
}
