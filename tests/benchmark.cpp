#include "persistence/CsvStorage.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <utility>
#include <vector>

#ifdef USE_REAL_ENGINE
#include "core/Engine.hpp"
#include "core/OrderHeap.hpp"
#include "core/UndoStack.hpp"
#endif

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#if defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__))
#include <cpuid.h>
#endif
#elif defined(__linux__) || defined(__APPLE__)
#include <sys/resource.h>
#endif

namespace {

using Clock = std::chrono::steady_clock;

// Bien volatile chan trinh bien dich -O2 toi uu xoa vong lap test
volatile size_t gSink = 0;

constexpr size_t kNumRuns = 5;

struct BenchmarkRow {
    size_t datasetSize = 0;
    std::string operation;
    std::string operationLabel;
    size_t opCount = 0;
    double avgK = -1.0; // >= 0 chi cho MC2 (wide & narrow)
    double baselineAvgMs = 0.0;
    double baselineWorstMs = 0.0;
    bool hasDsa = false;
    double dsaAvgMs = 0.0;
    double dsaWorstMs = 0.0;
    double speedup = 0.0;
};

struct TrieMemoryStats {
    size_t uniqueNodes = 0;
    size_t nodeBytes = 0;
    double nodesRamMB = 0.0;
    double leafSkuStorageMB = 0.0;
    double totalEstimatedMB = 0.0;
};

// Mo phong chinh xac bo cuc Trie::TrieNode trong include/core/Trie.hpp
struct TrieNodeLayout {
    static constexpr int ALPHABET_SIZE = 128;
    TrieNodeLayout* children[ALPHABET_SIZE];
    std::vector<std::string> skus;
    int passCount = 0;
};

double elapsedMs(Clock::time_point start, Clock::time_point end) {
    return std::chrono::duration<double, std::milli>(end - start).count();
}

double computeMedian(std::vector<double> vals) {
    if (vals.empty()) return 0.0;
    std::sort(vals.begin(), vals.end());
    size_t n = vals.size();
    if (n % 2 == 1) return vals[n / 2];
    return 0.5 * (vals[n / 2 - 1] + vals[n / 2]);
}

double getPeakRssMB() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        return static_cast<double>(pmc.PeakWorkingSetSize) / (1024.0 * 1024.0);
    }
    return 0.0;
#elif defined(__linux__)
    struct rusage ru{};
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
        return static_cast<double>(ru.ru_maxrss) / 1024.0;
    }
    return 0.0;
#elif defined(__APPLE__)
    struct rusage ru{};
    if (getrusage(RUSAGE_SELF, &ru) == 0) {
        return static_cast<double>(ru.ru_maxrss) / (1024.0 * 1024.0);
    }
    return 0.0;
#else
    return 0.0;
#endif
}

std::string normalizeForTrie(const std::string& s) {
    std::string res;
    res.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(s[i]);
        if (ch >= 32 && ch < 127) {
            res.push_back(static_cast<char>(std::tolower(ch)));
        }
    }
    return res;
}

TrieMemoryStats estimateTrieMemory(const std::vector<Product>& products) {
    std::vector<std::string> keys;
    keys.reserve(products.size());
    for (const auto& p : products) {
        std::string k = normalizeForTrie(p.name);
        if (!k.empty()) keys.push_back(std::move(k));
    }
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());

    size_t uniquePrefixes = 0;
    for (size_t i = 0; i < keys.size(); ++i) {
        if (i == 0) {
            uniquePrefixes += keys[i].size();
        } else {
            const std::string& prev = keys[i - 1];
            const std::string& curr = keys[i];
            size_t lcp = 0;
            size_t maxLcp = std::min(prev.size(), curr.size());
            while (lcp < maxLcp && prev[lcp] == curr[lcp]) ++lcp;
            uniquePrefixes += curr.size() - lcp;
        }
    }

    TrieMemoryStats stats;
    stats.uniqueNodes = 1 + uniquePrefixes; // +1 cho root_
    stats.nodeBytes = sizeof(TrieNodeLayout);
    stats.nodesRamMB = static_cast<double>(stats.uniqueNodes) * static_cast<double>(stats.nodeBytes) / (1024.0 * 1024.0);
    stats.leafSkuStorageMB = static_cast<double>(products.size()) * static_cast<double>(sizeof(std::string)) / (1024.0 * 1024.0);
    stats.totalEstimatedMB = stats.nodesRamMB + stats.leafSkuStorageMB;
    return stats;
}

void printEnvironmentInfo() {
    std::cout << "=== THONG SO MOI TRUONG DO ===\n";
#ifdef _WIN32
#if defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__))
    char brand[49];
    std::memset(brand, 0, sizeof(brand));
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    __get_cpuid(0x80000000U, &eax, &ebx, &ecx, &edx);
    if (eax >= 0x80000004U) {
        __get_cpuid(0x80000002U, &eax, &ebx, &ecx, &edx);
        std::memcpy(brand + 0,  &eax, 4);
        std::memcpy(brand + 4,  &ebx, 4);
        std::memcpy(brand + 8,  &ecx, 4);
        std::memcpy(brand + 12, &edx, 4);
        __get_cpuid(0x80000003U, &eax, &ebx, &ecx, &edx);
        std::memcpy(brand + 16, &eax, 4);
        std::memcpy(brand + 20, &ebx, 4);
        std::memcpy(brand + 24, &ecx, 4);
        std::memcpy(brand + 28, &edx, 4);
        __get_cpuid(0x80000004U, &eax, &ebx, &ecx, &edx);
        std::memcpy(brand + 32, &eax, 4);
        std::memcpy(brand + 36, &ebx, 4);
        std::memcpy(brand + 40, &ecx, 4);
        std::memcpy(brand + 44, &edx, 4);
        std::string cpuName(brand);
        size_t first = cpuName.find_first_not_of(' ');
        size_t last = cpuName.find_last_not_of(' ');
        if (first != std::string::npos) {
            cpuName = cpuName.substr(first, last - first + 1);
        }
        std::cout << "CPU: " << cpuName << "\n";
    }
#endif
    SYSTEM_INFO sysInfo{};
    GetSystemInfo(&sysInfo);
    std::cout << "Logical CPUs: " << sysInfo.dwNumberOfProcessors << "\n";

    MEMORYSTATUSEX memStatus{};
    memStatus.dwLength = sizeof(memStatus);
    if (GlobalMemoryStatusEx(&memStatus)) {
        double totalGB = static_cast<double>(memStatus.ullTotalPhys) / (1024.0 * 1024.0 * 1024.0);
        std::cout << std::fixed << std::setprecision(2)
                  << "RAM: " << totalGB << " GB\n";
    }

    const char* arch = "unknown";
    switch (sysInfo.wProcessorArchitecture) {
        case PROCESSOR_ARCHITECTURE_AMD64: arch = "x64 (AMD64)"; break;
        case PROCESSOR_ARCHITECTURE_ARM64: arch = "ARM64"; break;
        case PROCESSOR_ARCHITECTURE_INTEL: arch = "x86"; break;
        default: break;
    }
    std::cout << "OS: Windows (" << arch << ")\n";
#else
    std::cout << "OS: POSIX\n";
#endif
#ifdef __VERSION__
    std::cout << "Compiler: g++ " << __VERSION__ << "\n";
#endif
    std::cout << "So lan lap do trung vi: " << kNumRuns << " runs/moc\n";
    std::cout << "Don vi thoi gian: ms (6 chu so thap phan)\n";
    std::cout << "==============================\n";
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

bool linearAddProduct(std::vector<Product>& products, const Product& p) {
    for (const auto& existing : products) {
        if (existing.sku == p.sku) return false;
    }
    products.push_back(p);
    return true;
}

bool linearUpdatePrice(std::vector<Product>& products, const std::string& sku, long long newPrice) {
    for (auto& existing : products) {
        if (existing.sku == sku) {
            existing.price = newPrice;
            return true;
        }
    }
    return false;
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
             (orders[i].createdAt < orders[bestIdx].createdAt ||
              (orders[i].createdAt == orders[bestIdx].createdAt &&
               orders[i].orderId < orders[bestIdx].orderId)))) {
            bestIdx = i;
        }
    }
    if (bestIdx == orders.size()) return false;
    orders[bestIdx].status = OrderStatus::PROCESSED;
    outOrder = orders[bestIdx];
    return true;
}

bool linearCancelOrder(std::vector<Order>& orders, const std::string& orderId) {
    for (auto& o : orders) {
        if (o.orderId == orderId) {
            if (o.status != OrderStatus::PENDING) return false;
            o.status = OrderStatus::CANCELLED;
            return true;
        }
    }
    return false;
}

bool linearUpdatePriority(std::vector<Order>& orders, const std::string& orderId, int newPriority) {
    for (auto& o : orders) {
        if (o.orderId == orderId) {
            if (o.status != OrderStatus::PENDING) return false;
            o.priority = newPriority;
            return true;
        }
    }
    return false;
}

// =========================================================================
// SINH DU LIEU & TRUY VAN CO DINH SEED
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

std::vector<std::pair<long long, long long>> buildWidePriceQueries(size_t count) {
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

// Khoang gia hep de Avg k nam trong khoang [10..50] o ca 10k va 100k
std::vector<std::pair<long long, long long>> buildNarrowPriceQueries(size_t datasetSize, size_t count) {
    std::mt19937 rng(456);
    std::vector<std::pair<long long, long long>> queries;
    queries.reserve(count);
    if (datasetSize <= 10000) {
        // Vung > 17.5M chi co GPU (20% N = 2000 SP tren 551 buoc gia -> ~3.63 SP/buoc -> 7 buoc ~ 25 SP)
        std::uniform_int_distribution<long long> stepDist(0, 320);
        for (size_t i = 0; i < count; ++i) {
            long long lo = 18000000LL + stepDist(rng) * 50000LL;
            queries.push_back({lo, lo + 300000LL});
        }
    } else {
        // O 100k: GPU = 20000 SP tren 551 buoc gia -> ~36.3 SP/buoc -> 1 buoc gia duy nhat ~ 36 SP
        std::uniform_int_distribution<long long> stepDist(0, 338);
        for (size_t i = 0; i < count; ++i) {
            long long lo = 18000000LL + stepDist(rng) * 50000LL;
            queries.push_back({lo, lo});
        }
    }
    return queries;
}

std::vector<std::string> buildPrefixQueries(size_t count) {
    const std::vector<std::string> pool = {
        "NVIDIA", "AMD", "Intel", "Kingston", "Samsung", "Corsair",
        "ZOTAC", "MacBook", "RTX9090", "PlayStation", "Apple M4", "RazerVIP"
    };
    std::vector<std::string> queries;
    queries.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        queries.push_back(pool[i % pool.size()]);
    }
    return queries;
}

// Tron ngau nhien createdAt (khong tang don dieu hoan toan) de khop kich ban thuc te
std::vector<Order> buildMockOrders(const std::vector<Product>& products, size_t count) {
    std::mt19937 rng(999);
    std::uniform_int_distribution<size_t> prodDist(0, products.size() - 1);
    std::uniform_int_distribution<int> prioDist(1, 3);
    std::uniform_int_distribution<long long> jitterDist(-500000LL, 500000LL);
    std::vector<Order> orders;
    orders.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        Order o;
        o.orderId = "ORD-" + std::to_string(100000 + i);
        o.sku = products[prodDist(rng)].sku;
        o.quantity = 1;
        o.priority = prioDist(rng);
        o.createdAt = 1700000000000LL + static_cast<long long>(i) * 10LL + jitterDist(rng);
        o.status = OrderStatus::PENDING;
        orders.push_back(o);
    }
    return orders;
}

std::vector<Product> buildAddedProducts(size_t count) {
    std::mt19937 rng(2026);
    std::uniform_int_distribution<long long> priceStepDist(0, 560);
    std::vector<Product> added;
    added.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        Product p;
        p.sku = "BENCH-ADD-" + std::to_string(i + 1);
        p.name = "Bench Added Item #" + std::to_string(i + 1);
        p.category = "Peripheral";
        p.price = 2000000LL + priceStepDist(rng) * 50000LL;
        p.stock = 50;
        added.push_back(p);
    }
    return added;
}

// =========================================================================
// CHAY 1 LUOT DO CHO 1 MOC DU LIEU (10k HOAC 100k)
// =========================================================================
std::vector<BenchmarkRow> runSingleTrial(size_t datasetSize,
                                         const std::vector<Product>& products,
                                         const std::vector<std::string>& skuQueries,
                                         const std::vector<std::pair<long long, long long>>& widePriceQueries,
                                         const std::vector<std::pair<long long, long long>>& narrowPriceQueries,
                                         const std::vector<std::string>& prefixQueries,
                                         const std::vector<Order>& mockOrders,
                                         const std::vector<Product>& addedProducts,
                                         const std::vector<std::string>& updatePriceSkus,
                                         double& outPeakRssMB) {
    const size_t orderPoolCount = mockOrders.size();
    const size_t processOrderCount = 1000;
    const size_t cancelOrderCount = 200;
    const size_t updatePrioCount = 200;
    const size_t writeProductCount = addedProducts.size();
#ifdef USE_REAL_ENGINE
    const size_t undoStackOps = 1000;
    const size_t engineUndoOps = 50;
#endif

    std::vector<BenchmarkRow> rows;
    rows.reserve(14);

    auto makeRow = [&](const std::string& op, const std::string& label, size_t cnt, double avgK = -1.0) {
        BenchmarkRow r;
        r.datasetSize = datasetSize;
        r.operation = op;
        r.operationLabel = label;
        r.opCount = cnt;
        r.avgK = avgK;
        return r;
    };

    // 1. bulkLoadProducts (MergeSort + HashTable + Trie)
    {
        BenchmarkRow row = makeRow("bulk_load_products", "bulkLoadProducts", 1);
        auto t0 = Clock::now();
        std::vector<Product> baseCopy = products;
        auto t1 = Clock::now();
        gSink += baseCopy.size();
        row.baselineAvgMs = elapsedMs(t0, t1);
        row.baselineWorstMs = row.baselineAvgMs;

#ifdef USE_REAL_ENGINE
        Engine loadEngine;
        auto d0 = Clock::now();
        loadEngine.bulkLoadProducts(products);
        auto d1 = Clock::now();
        gSink += loadEngine.getProductBySku(products[0].sku) != nullptr ? 1 : 0;
        row.hasDsa = true;
        row.dsaAvgMs = elapsedMs(d0, d1);
        row.dsaWorstMs = row.dsaAvgMs;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 2. bulkLoadOrders (Floyd's Heapify O(M))
    {
        BenchmarkRow row = makeRow("bulk_load_orders", "bulkLoadOrders (Floyd)", 1);
        auto t0 = Clock::now();
        std::vector<Order> baseOrders = mockOrders;
        auto t1 = Clock::now();
        gSink += baseOrders.size();
        row.baselineAvgMs = elapsedMs(t0, t1);
        row.baselineWorstMs = row.baselineAvgMs;

#ifdef USE_REAL_ENGINE
        OrderHeap heap;
        auto d0 = Clock::now();
        heap.bulkLoad(mockOrders);
        auto d1 = Clock::now();
        gSink += heap.size();
        row.hasDsa = true;
        row.dsaAvgMs = elapsedMs(d0, d1);
        row.dsaWorstMs = row.dsaAvgMs;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

#ifdef USE_REAL_ENGINE
    Engine engine;
    engine.bulkLoadProducts(products);
    engine.bulkLoadOrders(mockOrders);
#endif

    // 3. MC1: findProductBySku
    {
        BenchmarkRow row = makeRow("sku_lookup", "MC1: findProductBySku", skuQueries.size());
        double totalMs = 0.0, worstMs = 0.0;
        size_t found = 0;
        for (const auto& sku : skuQueries) {
            auto q0 = Clock::now();
            if (linearFindSku(products, sku) != nullptr) ++found;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += found;
        row.baselineAvgMs = totalMs / static_cast<double>(skuQueries.size());
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        auto d0 = Clock::now();
        size_t foundDsa = 0;
        for (const auto& sku : skuQueries) {
            if (engine.getProductBySku(sku) != nullptr) ++foundDsa;
        }
        auto d1 = Clock::now();
        gSink += foundDsa;
        row.hasDsa = true;
        row.dsaAvgMs = elapsedMs(d0, d1) / static_cast<double>(skuQueries.size());

        double worstDsa = 0.0;
        size_t foundDsaW = 0;
        for (const auto& sku : skuQueries) {
            auto q0 = Clock::now();
            if (engine.getProductBySku(sku) != nullptr) ++foundDsaW;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += foundDsaW;
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 4. MC2 (rong): filterByPriceRange
    {
        BenchmarkRow row = makeRow("price_range_wide", "MC2 (rong): PriceRange", widePriceQueries.size(), 0.0);
        double totalMs = 0.0, worstMs = 0.0;
        size_t totalK = 0;
        for (const auto& q : widePriceQueries) {
            auto q0 = Clock::now();
            totalK += linearFilterPrice(products, q.first, q.second).size();
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += totalK;
        row.avgK = static_cast<double>(totalK) / static_cast<double>(widePriceQueries.size());
        row.baselineAvgMs = totalMs / static_cast<double>(widePriceQueries.size());
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t totalDsaK = 0;
        for (const auto& q : widePriceQueries) {
            auto q0 = Clock::now();
            totalDsaK += engine.filterByPriceRange(q.first, q.second).size();
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += totalDsaK;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(widePriceQueries.size());
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 5. MC2 (hep): filterByPriceRange (k ~ 10..50)
    {
        BenchmarkRow row = makeRow("price_range_narrow", "MC2 (hep): PriceRange", narrowPriceQueries.size(), 0.0);
        double totalMs = 0.0, worstMs = 0.0;
        size_t totalK = 0;
        for (const auto& q : narrowPriceQueries) {
            auto q0 = Clock::now();
            totalK += linearFilterPrice(products, q.first, q.second).size();
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += totalK;
        row.avgK = static_cast<double>(totalK) / static_cast<double>(narrowPriceQueries.size());
        row.baselineAvgMs = totalMs / static_cast<double>(narrowPriceQueries.size());
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t totalDsaK = 0;
        for (const auto& q : narrowPriceQueries) {
            auto q0 = Clock::now();
            totalDsaK += engine.filterByPriceRange(q.first, q.second).size();
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += totalDsaK;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(narrowPriceQueries.size());
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 6. R3: autocompleteByName
    {
        BenchmarkRow row = makeRow("autocomplete", "R3: autocompleteByName", prefixQueries.size());
        double totalMs = 0.0, worstMs = 0.0;
        size_t total = 0;
        for (const auto& prefix : prefixQueries) {
            auto q0 = Clock::now();
            total += linearAutocomplete(products, prefix, 10).size();
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += total;
        row.baselineAvgMs = totalMs / static_cast<double>(prefixQueries.size());
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        auto d0 = Clock::now();
        size_t totalDsa = 0;
        for (const auto& prefix : prefixQueries) {
            totalDsa += engine.autocompleteByName(prefix, 10).size();
        }
        auto d1 = Clock::now();
        gSink += totalDsa;
        row.hasDsa = true;
        row.dsaAvgMs = elapsedMs(d0, d1) / static_cast<double>(prefixQueries.size());

        double worstDsa = 0.0;
        size_t totalDsaW = 0;
        for (const auto& prefix : prefixQueries) {
            auto q0 = Clock::now();
            totalDsaW += engine.autocompleteByName(prefix, 10).size();
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += totalDsaW;
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 7. R4: push tu rong (bat dinh tre rehash)
    {
        BenchmarkRow row = makeRow("order_push", "R4: push (tu rong)", orderPoolCount);
        std::vector<Order> baseVec;
        double totalMs = 0.0, worstMs = 0.0;
        for (const auto& o : mockOrders) {
            auto q0 = Clock::now();
            baseVec.push_back(o);
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += baseVec.size();
        row.baselineAvgMs = totalMs / static_cast<double>(orderPoolCount);
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        OrderHeap heap;
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t pushed = 0;
        for (const auto& o : mockOrders) {
            auto q0 = Clock::now();
            if (heap.push(o)) ++pushed;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += pushed;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(orderPoolCount);
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 8. R4: popMax (processNextOrder)
    std::vector<Order> linearOrders = mockOrders;
    {
        BenchmarkRow row = makeRow("order_pop_max", "R4: popMax (process)", processOrderCount);
        Order processed;
        double totalMs = 0.0, worstMs = 0.0;
        size_t done = 0;
        for (size_t i = 0; i < processOrderCount; ++i) {
            auto q0 = Clock::now();
            if (linearProcessNextOrder(linearOrders, processed)) ++done;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += done;
        row.baselineAvgMs = totalMs / static_cast<double>(processOrderCount);
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t doneDsa = 0;
        for (size_t i = 0; i < processOrderCount; ++i) {
            auto q0 = Clock::now();
            if (engine.processNextOrder(processed)) ++doneDsa;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += doneDsa;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(processOrderCount);
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // Chon ngau nhien 200 don PENDING phan bo deu khap toan bo M don (fixed seed 1337)
    std::vector<size_t> pendingIndices;
    pendingIndices.reserve(linearOrders.size());
    for (size_t i = 0; i < linearOrders.size(); ++i) {
        if (linearOrders[i].status == OrderStatus::PENDING) {
            pendingIndices.push_back(i);
        }
    }
    std::mt19937 sampleRng(1337);
    std::shuffle(pendingIndices.begin(), pendingIndices.end(), sampleRng);

    std::vector<std::string> cancelIds;
    std::vector<std::pair<std::string, int>> updatePrioTargets;
    cancelIds.reserve(cancelOrderCount);
    updatePrioTargets.reserve(updatePrioCount);
    for (size_t idx : pendingIndices) {
        const Order& o = linearOrders[idx];
        if (cancelIds.size() < cancelOrderCount) {
            cancelIds.push_back(o.orderId);
        } else if (updatePrioTargets.size() < updatePrioCount) {
            int newPrio = (o.priority % 3) + 1;
            updatePrioTargets.push_back({o.orderId, newPrio});
        } else {
            break;
        }
    }

    // 9. R4: cancelOrder (tren don PENDING)
    {
        BenchmarkRow row = makeRow("order_cancel", "R4: cancelOrder", cancelIds.size());
        double totalMs = 0.0, worstMs = 0.0;
        size_t okCnt = 0;
        for (const auto& id : cancelIds) {
            auto q0 = Clock::now();
            if (linearCancelOrder(linearOrders, id)) ++okCnt;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += okCnt;
        row.baselineAvgMs = totalMs / static_cast<double>(cancelIds.size());
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t okDsa = 0;
        for (const auto& id : cancelIds) {
            auto q0 = Clock::now();
            if (engine.cancelOrder(id)) ++okDsa;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += okDsa;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(cancelIds.size());
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 10. R4: updatePriority (tren don PENDING)
    {
        BenchmarkRow row = makeRow("order_update_prio", "R4: updatePriority", updatePrioTargets.size());
        double totalMs = 0.0, worstMs = 0.0;
        size_t okCnt = 0;
        for (const auto& tgt : updatePrioTargets) {
            auto q0 = Clock::now();
            if (linearUpdatePriority(linearOrders, tgt.first, tgt.second)) ++okCnt;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += okCnt;
        row.baselineAvgMs = totalMs / static_cast<double>(updatePrioTargets.size());
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t okDsa = 0;
        for (const auto& tgt : updatePrioTargets) {
            auto q0 = Clock::now();
            if (engine.upgradeOrderPriority(tgt.first, tgt.second)) ++okDsa;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += okDsa;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(updatePrioTargets.size());
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 11. Ghi MC1/MC2: addProduct (cho thay danh doi O(N) cua PriceIndex::insert)
    std::vector<Product> baseProdsCopy = products;
    {
        BenchmarkRow row = makeRow("add_product", "MC1/2: addProduct", writeProductCount);
        double totalMs = 0.0, worstMs = 0.0;
        size_t okCnt = 0;
        for (const auto& p : addedProducts) {
            auto q0 = Clock::now();
            if (linearAddProduct(baseProdsCopy, p)) ++okCnt;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += okCnt;
        row.baselineAvgMs = totalMs / static_cast<double>(writeProductCount);
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t okDsa = 0;
        for (const auto& p : addedProducts) {
            auto q0 = Clock::now();
            if (engine.addProduct(p, false)) ++okDsa;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += okDsa;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(writeProductCount);
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

    // 12. Ghi MC1/MC2: updatePrice (cho thay danh doi O(N) cua PriceIndex::updatePrice)
    {
        BenchmarkRow row = makeRow("update_price", "MC1/2: updatePrice", updatePriceSkus.size());
        std::vector<long long> newPrices;
        newPrices.reserve(updatePriceSkus.size());
        for (size_t i = 0; i < updatePriceSkus.size(); ++i) {
            const Product* p = linearFindSku(baseProdsCopy, updatePriceSkus[i]);
            long long baseP = (p != nullptr) ? p->price : 5000000LL;
            newPrices.push_back(baseP + ((i % 2 == 0) ? 150000LL : 250000LL));
        }

        double totalMs = 0.0, worstMs = 0.0;
        size_t okCnt = 0;
        for (size_t i = 0; i < updatePriceSkus.size(); ++i) {
            auto q0 = Clock::now();
            if (linearUpdatePrice(baseProdsCopy, updatePriceSkus[i], newPrices[i])) ++okCnt;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += okCnt;
        row.baselineAvgMs = totalMs / static_cast<double>(updatePriceSkus.size());
        row.baselineWorstMs = worstMs;

#ifdef USE_REAL_ENGINE
        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t okDsa = 0;
        for (size_t i = 0; i < updatePriceSkus.size(); ++i) {
            auto q0 = Clock::now();
            if (engine.updateProductPrice(updatePriceSkus[i], newPrices[i], false)) ++okDsa;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += okDsa;
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(updatePriceSkus.size());
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
#endif
        rows.push_back(row);
    }

#ifdef USE_REAL_ENGINE
    // 13. R5: UndoStack thuan (O(1) circular buffer vs vector erase(begin))
    {
        BenchmarkRow row = makeRow("undo_stack_pure", "R5: UndoStack thuan", undoStackOps);
        UndoRecord sample{ActionType::UPDATE_PRICE, products[0], products[0].sku};
        UndoRecord out;

        std::vector<UndoRecord> baseStack;
        baseStack.reserve(50);
        for (size_t i = 0; i < 50; ++i) baseStack.push_back(sample);

        auto t0 = Clock::now();
        size_t okBase = 0;
        for (size_t i = 0; i < undoStackOps; ++i) {
            if (baseStack.size() >= 50) baseStack.erase(baseStack.begin());
            baseStack.push_back(sample);
            if (!baseStack.empty()) {
                out = baseStack.back();
                baseStack.pop_back();
                ++okBase;
            }
        }
        auto t1 = Clock::now();
        gSink += okBase + out.targetSku.size();
        row.baselineAvgMs = elapsedMs(t0, t1) / static_cast<double>(undoStackOps);

        double worstBase = 0.0;
        for (size_t i = 0; i < undoStackOps; ++i) {
            auto q0 = Clock::now();
            if (baseStack.size() >= 50) baseStack.erase(baseStack.begin());
            baseStack.push_back(sample);
            if (!baseStack.empty()) {
                out = baseStack.back();
                baseStack.pop_back();
            }
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            if (ms > worstBase) worstBase = ms;
        }
        row.baselineWorstMs = worstBase;

        UndoStack dsaStack(50);
        for (size_t i = 0; i < 50; ++i) dsaStack.push(sample);

        auto d0 = Clock::now();
        size_t okDsa = 0;
        for (size_t i = 0; i < undoStackOps; ++i) {
            dsaStack.push(sample);
            if (dsaStack.pop(out)) ++okDsa;
        }
        auto d1 = Clock::now();
        gSink += okDsa + out.targetSku.size();
        row.hasDsa = true;
        row.dsaAvgMs = elapsedMs(d0, d1) / static_cast<double>(undoStackOps);

        double worstDsa = 0.0;
        for (size_t i = 0; i < undoStackOps; ++i) {
            auto q0 = Clock::now();
            dsaStack.push(sample);
            dsaStack.pop(out);
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            if (ms > worstDsa) worstDsa = ms;
        }
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
        rows.push_back(row);
    }

    // 14. R5: Engine::undoLastProductAction (co dong bo PriceIndex)
    {
        BenchmarkRow row = makeRow("engine_undo", "R5: Engine::undo", engineUndoOps);
        std::vector<UndoRecord> baseUndoStack;
        baseUndoStack.reserve(engineUndoOps);

        for (size_t i = 0; i < engineUndoOps; ++i) {
            const std::string& sku = updatePriceSkus[i];
            const Product* p = linearFindSku(baseProdsCopy, sku);
            if (p != nullptr) {
                baseUndoStack.push_back({ActionType::UPDATE_PRICE, *p, sku});
                linearUpdatePrice(baseProdsCopy, sku, p->price + 100000LL);
            }
        }

        double totalMs = 0.0, worstMs = 0.0;
        size_t undoneBase = 0;
        while (!baseUndoStack.empty()) {
            UndoRecord rec = baseUndoStack.back();
            baseUndoStack.pop_back();
            auto q0 = Clock::now();
            if (linearUpdatePrice(baseProdsCopy, rec.targetSku, rec.previousState.price)) ++undoneBase;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalMs += ms;
            if (ms > worstMs) worstMs = ms;
        }
        gSink += undoneBase;
        row.baselineAvgMs = totalMs / static_cast<double>(engineUndoOps);
        row.baselineWorstMs = worstMs;

        for (size_t i = 0; i < engineUndoOps; ++i) {
            const std::string& sku = updatePriceSkus[i];
            const Product* p = engine.getProductBySku(sku);
            if (p != nullptr) {
                engine.updateProductPrice(sku, p->price + 100000LL, true);
            }
        }

        double totalDsaMs = 0.0, worstDsa = 0.0;
        size_t undoneDsa = 0;
        std::string msg;
        for (size_t i = 0; i < engineUndoOps; ++i) {
            auto q0 = Clock::now();
            if (engine.undoLastProductAction(msg)) ++undoneDsa;
            auto q1 = Clock::now();
            double ms = elapsedMs(q0, q1);
            totalDsaMs += ms;
            if (ms > worstDsa) worstDsa = ms;
        }
        gSink += undoneDsa + msg.size();
        row.hasDsa = true;
        row.dsaAvgMs = totalDsaMs / static_cast<double>(engineUndoOps);
        row.dsaWorstMs = worstDsa;
        row.speedup = (row.dsaAvgMs > 0.0) ? (row.baselineAvgMs / row.dsaAvgMs) : 0.0;
        rows.push_back(row);
    }
#endif

    outPeakRssMB = getPeakRssMB();
    return rows;
}

std::vector<BenchmarkRow> runMedianForSize(size_t datasetSize,
                                           size_t numRuns,
                                           double& outPeakRssMB,
                                           TrieMemoryStats* outTrieStats = nullptr) {
    std::vector<Product> products = CsvStorage::generateMockProducts(datasetSize);
    if (outTrieStats != nullptr) {
        *outTrieStats = estimateTrieMemory(products);
    }

    const size_t orderPoolCount = datasetSize; // M = 10.000 va M = 100.000 (ty le 10x)
    auto skuQueries = buildSkuQueries(products, 1000);
    auto widePriceQueries = buildWidePriceQueries(200);
    auto narrowPriceQueries = buildNarrowPriceQueries(datasetSize, 200);
    auto prefixQueries = buildPrefixQueries(200);
    auto mockOrders = buildMockOrders(products, orderPoolCount);
    auto addedProducts = buildAddedProducts(100);

    std::vector<std::string> updatePriceSkus;
    updatePriceSkus.reserve(100);
    std::mt19937 rng(777);
    std::uniform_int_distribution<size_t> dist(0, products.size() - 1);
    for (size_t i = 0; i < 100; ++i) {
        updatePriceSkus.push_back(products[dist(rng)].sku);
    }

    std::vector<std::vector<BenchmarkRow>> allRuns;
    allRuns.reserve(numRuns);
    double maxPeakRss = 0.0;
    for (size_t r = 0; r < numRuns; ++r) {
        double rss = 0.0;
        allRuns.push_back(runSingleTrial(datasetSize, products, skuQueries,
                                         widePriceQueries, narrowPriceQueries,
                                         prefixQueries, mockOrders,
                                         addedProducts, updatePriceSkus, rss));
        if (rss > maxPeakRss) maxPeakRss = rss;
    }
    outPeakRssMB = maxPeakRss;

    std::vector<BenchmarkRow> agg = allRuns[0];
    for (size_t i = 0; i < agg.size(); ++i) {
        std::vector<double> bAvg, bWorst, dAvg, dWorst;
        for (size_t r = 0; r < numRuns; ++r) {
            bAvg.push_back(allRuns[r][i].baselineAvgMs);
            bWorst.push_back(allRuns[r][i].baselineWorstMs);
            if (allRuns[r][i].hasDsa) {
                dAvg.push_back(allRuns[r][i].dsaAvgMs);
                dWorst.push_back(allRuns[r][i].dsaWorstMs);
            }
        }
        agg[i].baselineAvgMs = computeMedian(bAvg);
        agg[i].baselineWorstMs = computeMedian(bWorst);
        if (agg[i].hasDsa) {
            agg[i].dsaAvgMs = computeMedian(dAvg);
            agg[i].dsaWorstMs = computeMedian(dWorst);
            agg[i].speedup = (agg[i].dsaAvgMs > 0.0) ? (agg[i].baselineAvgMs / agg[i].dsaAvgMs) : 0.0;
        }
    }
    return agg;
}

void printTable(const std::string& title, const std::vector<BenchmarkRow>& rows) {
    std::cout << "\n=== " << title << " ===\n";
    std::cout << std::string(134, '=') << "\n";
    std::cout << std::left
              << std::setw(8)  << "N/M"
              << std::setw(24) << "Thao tac"
              << std::right
              << std::setw(8)  << "Ops"
              << std::setw(10) << "Avg k"
              << std::setw(16) << "Base Avg (ms)"
              << std::setw(17) << "Base Worst (ms)"
              << std::setw(16) << "DSA Avg (ms)"
              << std::setw(17) << "DSA Worst (ms)"
              << std::setw(11) << "Speedup" << "\n";
    std::cout << std::string(134, '-') << "\n";

    for (const auto& r : rows) {
        std::cout << std::left
                  << std::setw(8)  << r.datasetSize
                  << std::setw(24) << r.operationLabel
                  << std::right
                  << std::setw(8)  << r.opCount;
        if (r.avgK >= 0.0) {
            std::cout << std::fixed << std::setprecision(2) << std::setw(10) << r.avgK;
        } else {
            std::cout << std::setw(10) << "-";
        }
        std::cout << std::fixed << std::setprecision(6)
                  << std::setw(16) << r.baselineAvgMs
                  << std::setw(17) << r.baselineWorstMs;
        if (r.hasDsa) {
            std::cout << std::setw(16) << r.dsaAvgMs
                      << std::setw(17) << r.dsaWorstMs
                      << std::fixed << std::setprecision(2)
                      << std::setw(10) << r.speedup << "x\n";
        } else {
            std::cout << std::setw(16) << "N/A"
                      << std::setw(17) << "N/A"
                      << std::setw(11) << "N/A" << "\n";
        }
    }
    std::cout << std::string(134, '=') << "\n";
}

bool exportJson(const std::string& path,
                const std::vector<BenchmarkRow>& medianRows,
                const std::vector<BenchmarkRow>& reverseRows,
                double peakRss100kMB,
                const TrieMemoryStats& trieStats) {
    std::ofstream out(path);
    if (!out.is_open()) return false;

    out << std::fixed << std::setprecision(6);
    out << "{\n";
#ifdef USE_REAL_ENGINE
    out << "  \"mode\": \"baseline_vs_dsa\",\n";
#else
    out << "  \"mode\": \"baseline_only\",\n";
#endif
    out << "  \"unit\": \"ms\",\n";
    out << "  \"runs_per_size\": " << kNumRuns << ",\n";
    out << "  \"peak_rss_mb_100k\": " << std::setprecision(2) << peakRss100kMB << ",\n";
    out << "  \"trie_memory_100k\": {\n"
        << "    \"unique_nodes\": " << trieStats.uniqueNodes << ",\n"
        << "    \"sizeof_trie_node_bytes\": " << trieStats.nodeBytes << ",\n"
        << "    \"nodes_ram_mb\": " << std::setprecision(2) << trieStats.nodesRamMB << ",\n"
        << "    \"leaf_sku_storage_mb\": " << std::setprecision(2) << trieStats.leafSkuStorageMB << ",\n"
        << "    \"total_estimated_mb\": " << std::setprecision(2) << trieStats.totalEstimatedMB << "\n"
        << "  },\n";

    auto writeRows = [&](const char* key, const std::vector<BenchmarkRow>& list, bool trailingComma) {
        out << "  \"" << key << "\": [\n";
        out << std::setprecision(6);
        for (size_t i = 0; i < list.size(); ++i) {
            const auto& r = list[i];
            out << "    {\n"
                << "      \"dataset_size\": " << r.datasetSize << ",\n"
                << "      \"operation\": \"" << r.operation << "\",\n"
                << "      \"label\": \"" << r.operationLabel << "\",\n"
                << "      \"ops\": " << r.opCount << ",\n"
                << "      \"avg_k\": ";
            if (r.avgK >= 0.0) out << std::setprecision(2) << r.avgK << std::setprecision(6);
            else out << "null";
            out << ",\n"
                << "      \"baseline_avg_ms\": " << r.baselineAvgMs << ",\n"
                << "      \"baseline_worst_ms\": " << r.baselineWorstMs << ",\n";
            if (r.hasDsa) {
                out << "      \"dsa_avg_ms\": " << r.dsaAvgMs << ",\n"
                    << "      \"dsa_worst_ms\": " << r.dsaWorstMs << ",\n"
                    << "      \"speedup\": " << std::setprecision(2) << r.speedup << std::setprecision(6) << "\n";
            } else {
                out << "      \"dsa_avg_ms\": null,\n"
                    << "      \"dsa_worst_ms\": null,\n"
                    << "      \"speedup\": null\n";
            }
            out << "    }" << (i + 1 < list.size() ? "," : "") << "\n";
        }
        out << "  ]" << (trailingComma ? "," : "") << "\n";
    };

    writeRows("results_median", medianRows, true);
    writeRows("results_reverse_100k_to_10k", reverseRows, false);
    out << "}\n";
    return true;
}

} // namespace

int main() {
    printEnvironmentInfo();

    std::vector<BenchmarkRow> medianRows;
    double peakRss10kMB = 0.0;
    double peakRss100kMB = 0.0;
    TrieMemoryStats trieStats100k{};

    std::cout << "\n>>> Dang chay " << kNumRuns << " luot do cho N = M = 10.000...\n";
    auto med10k = runMedianForSize(10000, kNumRuns, peakRss10kMB);
    medianRows.insert(medianRows.end(), med10k.begin(), med10k.end());

    std::cout << ">>> Dang chay " << kNumRuns << " luot do cho N = M = 100.000...\n";
    auto med100k = runMedianForSize(100000, kNumRuns, peakRss100kMB, &trieStats100k);
    medianRows.insert(medianRows.end(), med100k.begin(), med100k.end());

    // Kiem chung dao thu tu: 100k -> 10k (1 luot moi moc)
    std::vector<BenchmarkRow> reverseRows;
    double revRss100k = 0.0, revRss10k = 0.0;
    std::cout << ">>> Dang chay kiem chung dao thu tu (100.000 -> 10.000)...\n";
    auto rev100k = runMedianForSize(100000, 1, revRss100k);
    auto rev10k = runMedianForSize(10000, 1, revRss10k);
    reverseRows.insert(reverseRows.end(), rev100k.begin(), rev100k.end());
    reverseRows.insert(reverseRows.end(), rev10k.begin(), rev10k.end());

    printTable("BANG SO LIEU TRUNG VI (5 LUOT, 10k -> 100k, DON VI: ms)", medianRows);
    printTable("KIEM CHUNG DAO THU TU (1 LUOT, 100k -> 10k, DON VI: ms)", reverseRows);

    std::cout << "\n=== BO NHO TAI MOC N = M = 100.000 ===\n"
              << std::fixed << std::setprecision(2)
              << "Peak RSS (ca tien trinh)     : " << peakRss100kMB << " MB\n"
              << "So nut Trie duy nhat (100k)  : " << trieStats100k.uniqueNodes << " nut\n"
              << "sizeof(TrieNode)             : " << trieStats100k.nodeBytes << " bytes\n"
              << "RAM mang nut Trie            : " << trieStats100k.nodesRamMB << " MB\n"
              << "RAM luu tru SKU la (vector)  : " << trieStats100k.leafSkuStorageMB << " MB\n"
              << "Tong RAM rieng cua Trie      : " << trieStats100k.totalEstimatedMB << " MB\n"
              << "=======================================\n";

    const std::string jsonPath = "benchmark_results.json";
    if (exportJson(jsonPath, medianRows, reverseRows, peakRss100kMB, trieStats100k)) {
        std::cout << "[OK] Da xuat ket qua ra file: " << jsonPath << "\n";
    } else {
        std::cout << "[!] Khong the ghi file: " << jsonPath << "\n";
    }
    return 0;
}
