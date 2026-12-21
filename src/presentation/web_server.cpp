#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#endif

#include "third_party/httplib.h"
#include "core/Engine.hpp"
#include "persistence/CsvStorage.hpp"

#include <chrono>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#ifndef USE_REAL_ENGINE
// Stub tam thoi cho Engine khi chua lien ket voi src/core/*.cpp
namespace {
std::vector<Product> gProducts;
std::vector<Order> gOrders;
std::string gLastAction;
} // namespace

HashTable::HashTable(size_t) {}
HashTable::~HashTable() {}
Trie::Trie() {}
Trie::~Trie() {}
UndoStack::UndoStack(size_t) {}

void Engine::bulkLoadProducts(const std::vector<Product>& products) { gProducts = products; }
void Engine::bulkLoadOrders(const std::vector<Order>& orders) { gOrders = orders; }

bool Engine::addProduct(const Product& product, bool recordUndo) {
    if (!product.isValid()) return false;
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
    if (newPrice <= 0) return false;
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
    if (minPrice <= 0 || maxPrice <= 0 || minPrice > maxPrice) {
        return {};
    }
    std::vector<Product> res;
    for (const auto& p : gProducts) {
        if (p.price >= minPrice && p.price <= maxPrice) res.push_back(p);
    }
    return res;
}

std::vector<Product> Engine::autocompleteByName(const std::string& prefix, size_t limit) const {
    std::vector<Product> res;
    std::string lowerPrefix = prefix;
    for (char& c : lowerPrefix) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    for (const auto& p : gProducts) {
        std::string lowerName = p.name;
        for (char& c : lowerName) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lowerName.rfind(lowerPrefix, 0) == 0) {
            res.push_back(p);
            if (res.size() >= limit) break;
        }
    }
    return res;
}

bool Engine::createOrder(const Order& order) {
    if (!order.isValid()) return false;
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
        if (bestIdx == -1 ||
            gOrders[i].priority > gOrders[bestIdx].priority ||
            (gOrders[i].priority == gOrders[bestIdx].priority &&
             gOrders[i].createdAt < gOrders[bestIdx].createdAt)) {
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
    if (newPriority < 1 || newPriority > 3) return false;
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
#endif

namespace {

constexpr const char* kProductsCsvPath = "data_products.csv";
constexpr const char* kOrdersCsvPath = "data_orders.csv";
constexpr const char* kBenchmarkJsonPath = "benchmark_results.json";

#ifdef USE_REAL_ENGINE
constexpr const char* kEngineMode = "real_dsa";
#else
constexpr const char* kEngineMode = "stub";
#endif

std::string jsonEscape(const std::string& s) {
    std::ostringstream oss;
    for (unsigned char c : s) {
        switch (c) {
            case '"':  oss << "\\\""; break;
            case '\\': oss << "\\\\"; break;
            case '\b': oss << "\\b"; break;
            case '\f': oss << "\\f"; break;
            case '\n': oss << "\\n"; break;
            case '\r': oss << "\\r"; break;
            case '\t': oss << "\\t"; break;
            default:
                if (c < 0x20) {
                    oss << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(c) << std::dec;
                } else {
                    oss << static_cast<char>(c);
                }
        }
    }
    return oss.str();
}

std::string orderStatusToString(OrderStatus status) {
    switch (status) {
        case OrderStatus::PENDING: return "PENDING";
        case OrderStatus::PROCESSED: return "PROCESSED";
        case OrderStatus::CANCELLED: return "CANCELLED";
    }
    return "PENDING";
}

std::string productToJson(const Product& p) {
    std::ostringstream oss;
    oss << "{"
        << "\"sku\":\"" << jsonEscape(p.sku) << "\","
        << "\"name\":\"" << jsonEscape(p.name) << "\","
        << "\"category\":\"" << jsonEscape(p.category) << "\","
        << "\"price\":" << p.price << ","
        << "\"stock\":" << p.stock
        << "}";
    return oss.str();
}

std::string productsToJsonArray(const std::vector<Product>& products) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < products.size(); ++i) {
        if (i > 0) oss << ",";
        oss << productToJson(products[i]);
    }
    oss << "]";
    return oss.str();
}

std::string orderToJson(const Order& o) {
    std::ostringstream oss;
    oss << "{"
        << "\"orderId\":\"" << jsonEscape(o.orderId) << "\","
        << "\"sku\":\"" << jsonEscape(o.sku) << "\","
        << "\"quantity\":" << o.quantity << ","
        << "\"priority\":" << o.priority << ","
        << "\"createdAt\":" << o.createdAt << ","
        << "\"status\":\"" << orderStatusToString(o.status) << "\""
        << "}";
    return oss.str();
}

std::string ordersToJsonArray(const std::vector<Order>& orders) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < orders.size(); ++i) {
        if (i > 0) oss << ",";
        oss << orderToJson(orders[i]);
    }
    oss << "]";
    return oss.str();
}

std::string buildMetaJson(const std::string& fn,
                          const std::string& structure,
                          const std::string& complexity,
                          double elapsedMs) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(4)
        << "{"
        << "\"function\":\"" << jsonEscape(fn) << "\","
        << "\"structure\":\"" << jsonEscape(structure) << "\","
        << "\"complexity\":\"" << jsonEscape(complexity) << "\","
        << "\"elapsed_ms\":" << elapsedMs << ","
        << "\"engine_mode\":\"" << kEngineMode << "\""
        << "}";
    return oss.str();
}

// Doc gia tri truong JSON don gian (string hoac so) tu body
bool extractJsonRawValue(const std::string& body, const std::string& key, std::string& outVal, bool& outIsString) {
    std::string pattern = "\"" + key + "\"";
    size_t pos = body.find(pattern);
    while (pos != std::string::npos) {
        size_t afterKey = pos + pattern.size();
        while (afterKey < body.size() && std::isspace(static_cast<unsigned char>(body[afterKey]))) ++afterKey;
        if (afterKey < body.size() && body[afterKey] == ':') {
            size_t valStart = afterKey + 1;
            while (valStart < body.size() && std::isspace(static_cast<unsigned char>(body[valStart]))) ++valStart;
            if (valStart >= body.size()) return false;

            if (body[valStart] == '"') {
                outIsString = true;
                std::string result;
                for (size_t i = valStart + 1; i < body.size(); ++i) {
                    if (body[i] == '\\' && i + 1 < body.size()) {
                        char next = body[++i];
                        switch (next) {
                            case '"': result.push_back('"'); break;
                            case '\\': result.push_back('\\'); break;
                            case '/': result.push_back('/'); break;
                            case 'n': result.push_back('\n'); break;
                            case 'r': result.push_back('\r'); break;
                            case 't': result.push_back('\t'); break;
                            default: result.push_back(next); break;
                        }
                    } else if (body[i] == '"') {
                        outVal = result;
                        return true;
                    } else {
                        result.push_back(body[i]);
                    }
                }
                return false;
            } else {
                outIsString = false;
                size_t valEnd = valStart;
                while (valEnd < body.size() && body[valEnd] != ',' && body[valEnd] != '}' &&
                       !std::isspace(static_cast<unsigned char>(body[valEnd]))) {
                    ++valEnd;
                }
                outVal = body.substr(valStart, valEnd - valStart);
                return !outVal.empty();
            }
        }
        pos = body.find(pattern, pos + pattern.size());
    }
    return false;
}

std::string getJsonString(const std::string& body, const std::string& key, const std::string& fallback = "") {
    std::string val;
    bool isStr = false;
    if (extractJsonRawValue(body, key, val, isStr)) {
        return val;
    }
    return fallback;
}

bool getJsonLongLong(const std::string& body, const std::string& key, long long& outNum) {
    std::string val;
    bool isStr = false;
    if (!extractJsonRawValue(body, key, val, isStr)) return false;
    try {
        size_t idx = 0;
        long long parsed = std::stoll(val, &idx);
        if (idx != val.size()) return false;
        outNum = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

bool getJsonInt(const std::string& body, const std::string& key, int& outNum) {
    long long tmp = 0;
    if (!getJsonLongLong(body, key, tmp)) return false;
    outNum = static_cast<int>(tmp);
    return true;
}

double elapsedMilliseconds(std::chrono::steady_clock::time_point t0, std::chrono::steady_clock::time_point t1) {
    return std::chrono::duration<double, std::milli>(t1 - t0).count();
}

void sendJson(httplib::Response& res, int status, const std::string& jsonBody) {
    res.status = status;
    res.set_content(jsonBody, "application/json; charset=utf-8");
}

bool fileExists(const std::string& path) {
    std::ifstream ifs(path);
    return ifs.good();
}

bool parseStrictLongLong(const std::string& raw, long long& out) {
    if (raw.empty()) return false;
    try {
        size_t idx = 0;
        long long parsed = std::stoll(raw, &idx);
        if (idx != raw.size()) return false;
        out = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

bool hasPendingOrderForSku(const Engine& engine, const std::string& sku) {
    const std::vector<Order> orders = engine.exportAllOrders();
    for (const auto& o : orders) {
        if (o.sku == sku && o.status == OrderStatus::PENDING) {
            return true;
        }
    }
    return false;
}

} // namespace

int main() {
    Engine engine;
    std::mutex engineMutex;

    // Khoi tao du lieu khi mo server
    std::vector<Product> initialProducts;
    if (fileExists(kProductsCsvPath) && CsvStorage::loadProducts(kProductsCsvPath, initialProducts) && !initialProducts.empty()) {
        std::cout << "[Khoi dong] Da nap " << initialProducts.size() << " san pham tu " << kProductsCsvPath << "\n";
    } else {
        initialProducts = CsvStorage::generateMockProducts(30);
        std::cout << "[Khoi dong] Chua co " << kProductsCsvPath << ", da sinh 30 san pham mau.\n";
    }
    engine.bulkLoadProducts(initialProducts);

    std::vector<Order> initialOrders;
    if (fileExists(kOrdersCsvPath) && CsvStorage::loadOrders(kOrdersCsvPath, initialOrders)) {
        engine.bulkLoadOrders(initialOrders);
        std::cout << "[Khoi dong] Da nap " << initialOrders.size() << " don hang tu " << kOrdersCsvPath << "\n";
    }

    httplib::Server svr;

    // Phuc vu tinh thu muc web/
    if (!svr.set_mount_point("/", "./web")) {
        std::cerr << "[Canh bao] Khong tim thay thu muc ./web\n";
    }

    // 1. GET /api/products (?minPrice=&maxPrice= | ?prefix=&limit= | tat ca)
    svr.Get("/api/products", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);

        if (req.has_param("prefix")) {
            std::string prefix = req.get_param_value("prefix");
            size_t limit = 10;
            if (req.has_param("limit")) {
                try {
                    long long l = std::stoll(req.get_param_value("limit"));
                    if (l > 0) limit = static_cast<size_t>(l);
                } catch (...) {}
            }

            auto t0 = std::chrono::steady_clock::now();
            std::vector<Product> items = engine.autocompleteByName(prefix, limit);
            auto t1 = std::chrono::steady_clock::now();

            std::ostringstream oss;
            oss << "{\"ok\":true,\"products\":" << productsToJsonArray(items)
                << ",\"meta\":" << buildMetaJson("Engine::autocompleteByName", "Trie", "O(L + k)", elapsedMilliseconds(t0, t1))
                << "}";
            sendJson(res, 200, oss.str());
            return;
        }

        if (req.has_param("minPrice") || req.has_param("maxPrice")) {
            long long minP = 1;
            long long maxP = 9000000000000000000LL;
            bool validParams = true;
            if (req.has_param("minPrice") && !req.get_param_value("minPrice").empty()) {
                validParams = parseStrictLongLong(req.get_param_value("minPrice"), minP);
            }
            if (validParams && req.has_param("maxPrice") && !req.get_param_value("maxPrice").empty()) {
                validParams = parseStrictLongLong(req.get_param_value("maxPrice"), maxP);
            }
            if (!validParams || minP <= 0 || maxP <= 0 || minP > maxP) {
                sendJson(res, 400, "{\"ok\":false,\"message\":\"Khoang gia khong hop le (yeu cau 0 < minPrice <= maxPrice).\"}");
                return;
            }

            auto t0 = std::chrono::steady_clock::now();
            std::vector<Product> items = engine.filterByPriceRange(minP, maxP);
            auto t1 = std::chrono::steady_clock::now();

            std::ostringstream oss;
            oss << "{\"ok\":true,\"products\":" << productsToJsonArray(items)
                << ",\"meta\":" << buildMetaJson("Engine::filterByPriceRange", "PriceIndex", "O(log N + k)", elapsedMilliseconds(t0, t1))
                << "}";
            sendJson(res, 200, oss.str());
            return;
        }

        auto t0 = std::chrono::steady_clock::now();
        std::vector<Product> items = engine.exportAllProducts();
        auto t1 = std::chrono::steady_clock::now();

        std::ostringstream oss;
        oss << "{\"ok\":true,\"products\":" << productsToJsonArray(items)
            << ",\"meta\":" << buildMetaJson("Engine::exportAllProducts", "HashTable", "O(N)", elapsedMilliseconds(t0, t1))
            << "}";
        sendJson(res, 200, oss.str());
    });

    // 2. GET /api/products/:sku
    svr.Get(R"(/api/products/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        std::string sku = req.matches[1];

        auto t0 = std::chrono::steady_clock::now();
        const Product* p = engine.getProductBySku(sku);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::getProductBySku", "HashTable", "O(1) trung binh", elapsedMilliseconds(t0, t1));
        if (!p) {
            sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong tim thay san pham voi SKU nay.\",\"meta\":" + meta + "}");
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"product\":" + productToJson(*p) + ",\"meta\":" + meta + "}");
    });

    // 3. POST /api/products
    svr.Post("/api/products", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        Product p;
        p.sku = getJsonString(req.body, "sku");
        p.name = getJsonString(req.body, "name");
        p.category = getJsonString(req.body, "category", "Peripheral");
        if (!getJsonLongLong(req.body, "price", p.price) || !getJsonInt(req.body, "stock", p.stock) || !p.isValid()) {
            sendJson(res, 400, "{\"ok\":false,\"message\":\"Du lieu san pham khong hop le (SKU, ten, gia > 0, ton kho >= 0).\"}");
            return;
        }

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.addProduct(p, true);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::addProduct", "HashTable / PriceIndex / Trie / UndoStack", "O(log N + L)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            sendJson(res, 409, "{\"ok\":false,\"message\":\"Khong the them san pham (SKU da ton tai hoac du lieu loi).\",\"meta\":" + meta + "}");
            return;
        }
        sendJson(res, 201, "{\"ok\":true,\"message\":\"Da them san pham thanh cong.\",\"product\":" + productToJson(p) + ",\"meta\":" + meta + "}");
    });

    // 4. PUT /api/products/:sku/price
    svr.Put(R"(/api/products/([^/]+)/price)", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        std::string sku = req.matches[1];
        long long newPrice = 0;
        if (!getJsonLongLong(req.body, "price", newPrice) || newPrice <= 0) {
            sendJson(res, 400, "{\"ok\":false,\"message\":\"Gia moi phai lon hon 0.\"}");
            return;
        }

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.updateProductPrice(sku, newPrice, true);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::updateProductPrice", "HashTable / PriceIndex / UndoStack", "O(log N)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong tim thay SKU de cap nhat gia.\",\"meta\":" + meta + "}");
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"Da cap nhat gia san pham.\",\"meta\":" + meta + "}");
    });

    // 5. PUT /api/products/:sku/stock
    svr.Put(R"(/api/products/([^/]+)/stock)", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        std::string sku = req.matches[1];
        int delta = 0;
        if (!getJsonInt(req.body, "delta", delta) && !getJsonInt(req.body, "deltaStock", delta)) {
            sendJson(res, 400, "{\"ok\":false,\"message\":\"Thieu gia tri thay doi ton kho (delta).\"}");
            return;
        }

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.updateProductStock(sku, delta, true);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::updateProductStock", "HashTable / UndoStack", "O(1) trung binh", elapsedMilliseconds(t0, t1));
        if (!ok) {
            sendJson(res, 400, "{\"ok\":false,\"message\":\"Khong tim thay SKU hoac ton kho sau cap nhat bi am.\",\"meta\":" + meta + "}");
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"Da cap nhat ton kho.\",\"meta\":" + meta + "}");
    });

    // 6. DELETE /api/products/:sku
    svr.Delete(R"(/api/products/([^/]+))", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        std::string sku = req.matches[1];

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.removeProduct(sku, true);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::removeProduct", "HashTable / PriceIndex / Trie / UndoStack", "O(log N + L)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            if (engine.getProductBySku(sku) == nullptr) {
                sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong tim thay SKU de xoa.\",\"meta\":" + meta + "}");
            } else if (hasPendingOrderForSku(engine, sku)) {
                sendJson(res, 409, "{\"ok\":false,\"message\":\"Khong the xoa san pham vi dang co don hang PENDING tham chieu toi SKU nay.\",\"meta\":" + meta + "}");
            } else {
                sendJson(res, 400, "{\"ok\":false,\"message\":\"Xoa san pham that bai.\",\"meta\":" + meta + "}");
            }
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"Da xoa san pham.\",\"meta\":" + meta + "}");
    });

    // 7. GET /api/orders
    svr.Get("/api/orders", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);

        auto t0 = std::chrono::steady_clock::now();
        std::vector<Order> orders = engine.exportAllOrders();
        auto t1 = std::chrono::steady_clock::now();

        std::ostringstream oss;
        oss << "{\"ok\":true,\"orders\":" << ordersToJsonArray(orders)
            << ",\"meta\":" << buildMetaJson("Engine::exportAllOrders", "OrderHeap", "O(N)", elapsedMilliseconds(t0, t1))
            << "}";
        sendJson(res, 200, oss.str());
    });

    // 8. POST /api/orders
    svr.Post("/api/orders", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        Order o;
        o.orderId = getJsonString(req.body, "orderId");
        o.sku = getJsonString(req.body, "sku");
        if (!getJsonInt(req.body, "quantity", o.quantity)) o.quantity = 0;
        if (!getJsonInt(req.body, "priority", o.priority)) o.priority = 1;
        long long createdAt = 0;
        if (getJsonLongLong(req.body, "createdAt", createdAt) && createdAt > 0) {
            o.createdAt = createdAt;
        } else {
            o.createdAt = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        }
        o.status = OrderStatus::PENDING;

        if (!o.isValid()) {
            sendJson(res, 400, "{\"ok\":false,\"message\":\"Thong tin don hang khong hop le (ma don, SKU, so luong > 0, uu tien 1..3).\"}");
            return;
        }

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.createOrder(o);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::createOrder", "OrderHeap / HashTable", "O(log M)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            if (engine.findOrder(o.orderId) != nullptr) {
                sendJson(res, 409, "{\"ok\":false,\"message\":\"Ma don hang da ton tai.\",\"meta\":" + meta + "}");
            } else if (const Product* p = engine.getProductBySku(o.sku); p == nullptr) {
                sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong tim thay san pham voi SKU nay.\",\"meta\":" + meta + "}");
            } else if (p->stock < o.quantity) {
                std::string msg = "Khong du ton kho (ton kho hien tai: " + std::to_string(p->stock)
                                + ", yeu cau: " + std::to_string(o.quantity) + ").";
                sendJson(res, 409, "{\"ok\":false,\"message\":\"" + jsonEscape(msg) + "\",\"meta\":" + meta + "}");
            } else {
                sendJson(res, 400, "{\"ok\":false,\"message\":\"Tao don hang that bai.\",\"meta\":" + meta + "}");
            }
            return;
        }
        sendJson(res, 201, "{\"ok\":true,\"message\":\"Da tao don hang moi.\",\"order\":" + orderToJson(o) + ",\"meta\":" + meta + "}");
    });

    // 9. POST /api/orders/process
    svr.Post("/api/orders/process", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        Order processed;

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.processNextOrder(processed);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::processNextOrder", "OrderHeap", "O(log M)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong con don hang PENDING nao trong hang doi.\",\"meta\":" + meta + "}");
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"Da xu ly don uu tien cao nhat.\",\"order\":" + orderToJson(processed) + ",\"meta\":" + meta + "}");
    });

    // 10. PUT /api/orders/:id/cancel
    svr.Put(R"(/api/orders/([^/]+)/cancel)", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        std::string orderId = req.matches[1];

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.cancelOrder(orderId);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::cancelOrder", "OrderHeap", "O(log M)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            const Order* existing = engine.findOrder(orderId);
            if (existing == nullptr) {
                sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong tim thay don hang.\",\"meta\":" + meta + "}");
            } else {
                std::string msg = "Don hang da duoc xu ly hoac da huy (" + orderStatusToString(existing->status) + ").";
                sendJson(res, 409, "{\"ok\":false,\"message\":\"" + jsonEscape(msg) + "\",\"meta\":" + meta + "}");
            }
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"Da huy don hang.\",\"meta\":" + meta + "}");
    });

    // 11. PUT /api/orders/:id/priority
    svr.Put(R"(/api/orders/([^/]+)/priority)", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        std::string orderId = req.matches[1];
        int newPriority = 0;
        if (!getJsonInt(req.body, "priority", newPriority) || newPriority < 1 || newPriority > 3) {
            sendJson(res, 400, "{\"ok\":false,\"message\":\"Muc uu tien phai nam trong khoang 1..3.\"}");
            return;
        }

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.upgradeOrderPriority(orderId, newPriority);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::upgradeOrderPriority", "OrderHeap", "O(log M)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            const Order* existing = engine.findOrder(orderId);
            if (existing == nullptr) {
                sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong tim thay don hang.\",\"meta\":" + meta + "}");
            } else {
                std::string msg = "Don hang da duoc xu ly hoac da huy (" + orderStatusToString(existing->status) + ").";
                sendJson(res, 409, "{\"ok\":false,\"message\":\"" + jsonEscape(msg) + "\",\"meta\":" + meta + "}");
            }
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"Da cap nhat muc uu tien don hang.\",\"meta\":" + meta + "}");
    });

    // 12. POST /api/undo
    svr.Post("/api/undo", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);
        std::string msg;

        auto t0 = std::chrono::steady_clock::now();
        bool ok = engine.undoLastProductAction(msg);
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("Engine::undoLastProductAction", "UndoStack", "O(1) / O(log N)", elapsedMilliseconds(t0, t1));
        if (!ok) {
            std::string errMsg = !msg.empty() ? msg : "Khong co thao tac kho nao de hoan tac.";
            int statusCode = (errMsg.find("PENDING") != std::string::npos) ? 409 : 400;
            sendJson(res, statusCode, "{\"ok\":false,\"message\":\"" + jsonEscape(errMsg) + "\",\"meta\":" + meta + "}");
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"" + jsonEscape(msg) + "\",\"meta\":" + meta + "}");
    });

    // 13. POST /api/save
    svr.Post("/api/save", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lock(engineMutex);

        auto t0 = std::chrono::steady_clock::now();
        bool savedProducts = CsvStorage::saveProducts(kProductsCsvPath, engine.exportAllProducts());
        bool savedOrders = CsvStorage::saveOrders(kOrdersCsvPath, engine.exportAllOrders());
        auto t1 = std::chrono::steady_clock::now();

        std::string meta = buildMetaJson("CsvStorage::saveProducts & saveOrders", "Persistence (CSV)", "O(N + M)", elapsedMilliseconds(t0, t1));
        if (!savedProducts || !savedOrders) {
            sendJson(res, 500, "{\"ok\":false,\"message\":\"Luu file CSV that bai.\",\"meta\":" + meta + "}");
            return;
        }
        sendJson(res, 200, "{\"ok\":true,\"message\":\"Da luu kho hang va don hang ra file CSV.\",\"meta\":" + meta + "}");
    });

    // 14. GET /api/benchmark
    svr.Get("/api/benchmark", [&](const httplib::Request&, httplib::Response& res) {
        std::ifstream ifs(kBenchmarkJsonPath, std::ios::binary);
        if (!ifs.is_open()) {
            sendJson(res, 404, "{\"ok\":false,\"message\":\"Khong tim thay file benchmark_results.json.\"}");
            return;
        }
        std::ostringstream oss;
        oss << ifs.rdbuf();
        sendJson(res, 200, oss.str());
    });

    std::cout << "====================================================\n";
    std::cout << "  DSA Electronics Store Web Server\n";
    std::cout << "  Che do Engine : " << kEngineMode << "\n";
    std::cout << "  Dia chi       : http://localhost:8080\n";
    std::cout << "====================================================\n";

    if (!svr.listen("0.0.0.0", 8080)) {
        std::cerr << "[Loi] Khong the mo cong 8080.\n";
        return 1;
    }
    return 0;
}
