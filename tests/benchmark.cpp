#include "persistence/CsvStorage.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#ifdef USE_REAL_ENGINE
#include "core/Engine.hpp"
#endif

namespace {

using Clock = std::chrono::steady_clock;

// Bien volatile chan trinh bien dich -O2 toi uu xoa vong lap test
volatile size_t gSink = 0;

struct BenchmarkRow {
    size_t datasetSize = 0;
    std::string operation;
    std::string operationLabel;
    size_t queryCount = 0;
    double baselineMs = 0.0;
    bool hasDsa = false;
    double dsaMs = 0.0;
};

double elapsedMs(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

// =========================================================================
// BASELINE TUYEN TINH O(n) DUNG std::vector DE DOI CHUNG
// =========================================================================
const Product* linearFindSku(const std::vector<Product>& products, const std::string& sku) {
    for (const auto& p : products) {
        if (p.sku == sku) return &p;
    }
    return nullptr;
}

std::vector<Product> linearFilterPrice(const std::vector<Product>& products,
                                       long long minPrice, long long maxPrice) {
    std::vector<Product> res;
    for (const auto& p : products) {
        if (p.price >= minPrice && p.price <= maxPrice) {
            res.push_back(p);
        }
    }
    return res;
}

std::vector<Product> linearAutocomplete(const std::vector<Product>& products,
                                        const std::string& prefix, size_t limit) {
    std::vector<Product> res;
    for (const auto& p : products) {
        if (p.name.rfind(prefix, 0) == 0) {
            res.push_back(p);
            if (res.size() >= limit) break;
        }
    }
    return res;
}

bool linearProcessNextOrder(std::vector<Order>& orders, Order& outOrder) {
    size_t bestIdx = orders.size();
    for (size_t i = 0; i < orders.size(); ++i) {
        if (orders[i].status != OrderStatus::PENDING) continue;
        if (bestIdx == orders.size() ||
            orders[i].priority > orders[bestIdx].priority ||
            (orders[i].priority == orders[bestIdx].priority &&
             orders[i].createdAt < orders[bestIdx].createdAt)) {
            bestIdx = i;
        }
    }
    if (bestIdx == orders.size()) return false;
    orders[bestIdx].status = OrderStatus::PROCESSED;
    outOrder = orders[bestIdx];
    return true;
}

// =========================================================================
// SINH BO TRUY VAN CO DINH SEED DE MOI LAN DO DEU CONG BANG
// =========================================================================
std::vector<std::string> buildSkuQueries(const std::vector<Product>& products, size_t count) {
    std::mt19937 rng(42);
    std::uniform_int_distribution<size_t> dist(0, products.size() - 1);
    std::vector<std::string> queries;
    queries.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        if (i % 5 == 0) {
            queries.push_back("SKU-NOT-FOUND-" + std::to_string(i));
        } else {
            queries.push_back(products[dist(rng)].sku);
        }
    }
    return queries;
}

std::vector<std::pair<long long, long long>> buildPriceQueries(size_t count) {
    std::mt19937 rng(123);
    std::uniform_int_distribution<long long> minDist(1000000, 20000000);
    std::uniform_int_distribution<long long> spanDist(500000, 10000000);
    std::vector<std::pair<long long, long long>> queries;
    queries.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        long long lo = minDist(rng);
        queries.push_back({lo, lo + spanDist(rng)});
    }
    return queries;
}

std::vector<std::string> buildPrefixQueries(size_t count) {
    const std::vector<std::string> pool = {
        // 6 tien to pho bien (khop som trong du lieu gia lap)
        "NVIDIA", "AMD", "Intel", "Kingston", "Samsung", "Corsair",
        // 6 tien to hiem / khong ton tai / go sai (ep duyet het toan bo N san pham)
        "ZOTAC", "MacBook", "RTX9090", "PlayStation", "Apple M4", "RazerVIP"
    };
    std::vector<std::string> queries;
    queries.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        queries.push_back(pool[i % pool.size()]);
    }
    return queries;
}

std::vector<Order> buildMockOrders(const std::vector<Product>& products, size_t count) {
    std::mt19937 rng(999);
    std::uniform_int_distribution<size_t> prodDist(0, products.size() - 1);
    std::uniform_int_distribution<int> prioDist(1, 3);
    std::vector<Order> orders;
    orders.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        Order o;
        o.orderId = "ORD-" + std::to_string(100000 + i);
        o.sku = products[prodDist(rng)].sku;
        o.quantity = 1;
        o.priority = prioDist(rng);
        o.createdAt = 1700000000000LL + static_cast<long long>(i);
        o.status = OrderStatus::PENDING;
        orders.push_back(o);
    }
    return orders;
}

// =========================================================================
// CHAY DO HIEU NANG CHO 1 MOC DU LIEU (10k HOAC 100k)
// =========================================================================
void runBenchmarkForSize(size_t datasetSize, std::vector<BenchmarkRow>& rows) {
    std::cout << "\n>>> Dang chuan bi du lieu N = " << datasetSize << " san pham...\n";
    std::vector<Product> products = CsvStorage::generateMockProducts(datasetSize);

    const size_t skuQueryCount = 1000;
    const size_t rangeQueryCount = 200;
    const size_t prefixQueryCount = 200;
    const size_t orderPoolCount = (datasetSize <= 10000) ? 5000 : 20000;
    const size_t processOrderCount = 1000;

    auto skuQueries = buildSkuQueries(products, skuQueryCount);
    auto priceQueries = buildPriceQueries(rangeQueryCount);
    auto prefixQueries = buildPrefixQueries(prefixQueryCount);
    auto mockOrders = buildMockOrders(products, orderPoolCount);

#ifdef USE_REAL_ENGINE
    Engine engine;
    engine.bulkLoadProducts(products);
    engine.bulkLoadOrders(mockOrders);
#endif

    // 1. Tra cuu theo SKU (1000 truy van)
    {
        BenchmarkRow row{datasetSize, "sku_lookup", "Tra cuu SKU", skuQueryCount, 0.0, false, 0.0};
        auto t0 = Clock::now();
        size_t found = 0;
        for (const auto& sku : skuQueries) {
            if (linearFindSku(products, sku) != nullptr) ++found;
        }
        auto t1 = Clock::now();
        gSink += found;
        row.baselineMs = elapsedMs(t0, t1);

#ifdef USE_REAL_ENGINE
        auto d0 = Clock::now();
        size_t foundDsa = 0;
        for (const auto& sku : skuQueries) {
            if (engine.getProductBySku(sku) != nullptr) ++foundDsa;
        }
        auto d1 = Clock::now();
        gSink += foundDsa;
        row.hasDsa = true;
        row.dsaMs = elapsedMs(d0, d1);
#endif
        rows.push_back(row);
    }

    // 2. Loc theo khoang gia (200 truy van)
    {
        BenchmarkRow row{datasetSize, "price_range", "Loc khoang gia", rangeQueryCount, 0.0, false, 0.0};
        auto t0 = Clock::now();
        size_t total = 0;
        for (const auto& q : priceQueries) {
            total += linearFilterPrice(products, q.first, q.second).size();
        }
        auto t1 = Clock::now();
        gSink += total;
        row.baselineMs = elapsedMs(t0, t1);

#ifdef USE_REAL_ENGINE
        auto d0 = Clock::now();
        size_t totalDsa = 0;
        for (const auto& q : priceQueries) {
            totalDsa += engine.filterByPriceRange(q.first, q.second).size();
        }
        auto d1 = Clock::now();
        gSink += totalDsa;
        row.hasDsa = true;
        row.dsaMs = elapsedMs(d0, d1);
#endif
        rows.push_back(row);
    }

    // 3. Goi y ten theo tien to (200 truy van, limit = 10)
    {
        BenchmarkRow row{datasetSize, "autocomplete", "Goi y tien to", prefixQueryCount, 0.0, false, 0.0};
        auto t0 = Clock::now();
        size_t total = 0;
        for (const auto& prefix : prefixQueries) {
            total += linearAutocomplete(products, prefix, 10).size();
        }
        auto t1 = Clock::now();
        gSink += total;
        row.baselineMs = elapsedMs(t0, t1);

#ifdef USE_REAL_ENGINE
        auto d0 = Clock::now();
        size_t totalDsa = 0;
        for (const auto& prefix : prefixQueries) {
            totalDsa += engine.autocompleteByName(prefix, 10).size();
        }
        auto d1 = Clock::now();
        gSink += totalDsa;
        row.hasDsa = true;
        row.dsaMs = elapsedMs(d0, d1);
#endif
        rows.push_back(row);
    }

    // 4. Dieu phoi don hang uu tien (xu ly 1000 don tu hang doi cho)
    {
        BenchmarkRow row{datasetSize, "order_dispatch", "Xu ly don uu tien", processOrderCount, 0.0, false, 0.0};
        std::vector<Order> linearOrders = mockOrders;
        Order processed;
        auto t0 = Clock::now();
        size_t done = 0;
        for (size_t i = 0; i < processOrderCount; ++i) {
            if (linearProcessNextOrder(linearOrders, processed)) ++done;
        }
        auto t1 = Clock::now();
        gSink += done;
        row.baselineMs = elapsedMs(t0, t1);

#ifdef USE_REAL_ENGINE
        auto d0 = Clock::now();
        size_t doneDsa = 0;
        for (size_t i = 0; i < processOrderCount; ++i) {
            if (engine.processNextOrder(processed)) ++doneDsa;
        }
        auto d1 = Clock::now();
        gSink += doneDsa;
        row.hasDsa = true;
        row.dsaMs = elapsedMs(d0, d1);
#endif
        rows.push_back(row);
    }
}

void printSummaryTable(const std::vector<BenchmarkRow>& rows) {
    std::cout << "\n================================================================================\n";
    std::cout << std::left
              << std::setw(10) << "N"
              << std::setw(22) << "Thao tac"
              << std::right
              << std::setw(10) << "Truy van"
              << std::setw(16) << "Baseline (ms)"
              << std::setw(16) << "DSA Core (ms)" << "\n";
    std::cout << std::string(74, '-') << "\n";

    std::cout << std::fixed << std::setprecision(3);
    for (const auto& r : rows) {
        std::cout << std::left
                  << std::setw(10) << r.datasetSize
                  << std::setw(22) << r.operationLabel
                  << std::right
                  << std::setw(10) << r.queryCount
                  << std::setw(16) << r.baselineMs;
        if (r.hasDsa) {
            std::cout << std::setw(16) << r.dsaMs << "\n";
        } else {
            std::cout << std::setw(16) << "N/A" << "\n";
        }
    }
    std::cout << "================================================================================\n";
}

bool exportJson(const std::string& path, const std::vector<BenchmarkRow>& rows) {
    std::ofstream out(path);
    if (!out.is_open()) return false;

    out << std::fixed << std::setprecision(3);
    out << "{\n";
#ifdef USE_REAL_ENGINE
    out << "  \"mode\": \"baseline_vs_dsa\",\n";
#else
    out << "  \"mode\": \"baseline_only\",\n";
#endif
    out << "  \"results\": [\n";
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto& r = rows[i];
        out << "    {\n"
            << "      \"dataset_size\": " << r.datasetSize << ",\n"
            << "      \"operation\": \"" << r.operation << "\",\n"
            << "      \"label\": \"" << r.operationLabel << "\",\n"
            << "      \"queries\": " << r.queryCount << ",\n"
            << "      \"baseline_ms\": " << r.baselineMs << ",\n"
            << "      \"dsa_ms\": ";
        if (r.hasDsa) {
            out << r.dsaMs;
        } else {
            out << "null";
        }
        out << "\n    }" << (i + 1 < rows.size() ? "," : "") << "\n";
    }
    out << "  ]\n";
    out << "}\n";
    return true;
}

} // namespace

int main() {
    std::vector<BenchmarkRow> rows;
    runBenchmarkForSize(10000, rows);
    runBenchmarkForSize(100000, rows);

    printSummaryTable(rows);

    const std::string jsonPath = "benchmark_results.json";
    if (exportJson(jsonPath, rows)) {
        std::cout << "[OK] Da xuat ket qua ra file: " << jsonPath << "\n";
    } else {
        std::cout << "[!] Khong the ghi file: " << jsonPath << "\n";
    }
    return 0;
}