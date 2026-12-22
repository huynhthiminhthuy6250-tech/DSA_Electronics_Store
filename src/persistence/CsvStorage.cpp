#include "../../include/persistence/CsvStorage.hpp"
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <iomanip>
#include <cstdio>
namespace {

// 1. Xóa ký tự '\r' thừa ở cuối dòng trên Windows
void stripCarriageReturn(std::string& line) {
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
}

// 2. Bọc ngoặc kép nếu chuỗi chứa dấu phẩy hoặc ngoặc kép
std::string escapeCsvField(const std::string& field) {
    bool needQuotes = false;
    for (char c : field) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needQuotes = true;
            break;
        }
    }
    if (!needQuotes) return field;

    std::string escaped = "\"";
    for (char c : field) {
        if (c == '"') escaped += "\"\"";
        else escaped += c;
    }
    escaped += "\"";
    return escaped;
}

// 3. Tách 1 dòng CSV thành các cột (an toàn với chuỗi có dấu phẩy)
std::vector<std::string> parseCsvLine(const std::string& line) {
    std::vector<std::string> cols;
    std::string current;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current += c;
            }
        } else {
            if (c == '"') {
                inQuotes = true;
            } else if (c == ',') {
                cols.push_back(current);
                current.clear();
            } else {
                current += c;
            }
        }
    }
    cols.push_back(current);
    return cols;
}

// 4. Chuyển đổi qua lại giữa enum OrderStatus và chuỗi CSV
std::string orderStatusToString(OrderStatus status) {
    switch (status) {
        case OrderStatus::PENDING:   return "PENDING";
        case OrderStatus::PROCESSED: return "PROCESSED";
        case OrderStatus::CANCELLED: return "CANCELLED";
    }
    return "PENDING";
}

bool stringToOrderStatus(const std::string& str, OrderStatus& outStatus) {
    if (str == "PENDING")   { outStatus = OrderStatus::PENDING;   return true; }
    if (str == "PROCESSED") { outStatus = OrderStatus::PROCESSED; return true; }
    if (str == "CANCELLED") { outStatus = OrderStatus::CANCELLED; return true; }
    return false;
}

} // namespace
bool CsvStorage::saveProducts(const std::string& filepath, const std::vector<Product>& products) {
    std::ofstream out(filepath);
    if (!out.is_open()) {
        std::cerr << "[CsvStorage] Khong mo duoc file de ghi: " << filepath << "\n";
        return false;
    }

    out << "sku,name,category,price,stock\n";
    for (const auto& p : products) {
        out << escapeCsvField(p.sku) << ","
            << escapeCsvField(p.name) << ","
            << escapeCsvField(p.category) << ","
            << p.price << ","
            << p.stock << "\n";
    }
    return out.good();
}

bool CsvStorage::loadProducts(const std::string& filepath, std::vector<Product>& outProducts) {
    outProducts.clear();

    std::ifstream in(filepath);
    if (!in.is_open()) {
        std::cerr << "[CsvStorage] Khong mo duoc file de doc: " << filepath << "\n";
        return false;
    }

    std::string line;
    bool isFirstLine = true;
    while (std::getline(in, line)) {
        stripCarriageReturn(line);
        if (line.empty()) continue;

        if (isFirstLine) {
            isFirstLine = false;
            if (line.rfind("sku,", 0) == 0) continue;
        }

        std::vector<std::string> cols = parseCsvLine(line);
        if (cols.size() < 5) continue;

        try {
            Product p;
            p.sku = cols[0];
            p.name = cols[1];
            p.category = cols[2];
            p.price = std::stoll(cols[3]);
            p.stock = std::stoi(cols[4]);

            if (p.isValid()) {
                outProducts.push_back(p);
            }
        } catch (...) {
            // Bỏ qua dòng bị lỗi định dạng số
        }
    }
    return true;
}
bool CsvStorage::saveOrders(const std::string& filepath, const std::vector<Order>& orders) {
    std::ofstream out(filepath);
    if (!out.is_open()) {
        std::cerr << "[CsvStorage] Khong mo duoc file de ghi: " << filepath << "\n";
        return false;
    }

    out << "orderId,sku,quantity,priority,createdAt,status\n";
    for (const auto& o : orders) {
        out << escapeCsvField(o.orderId) << ","
            << escapeCsvField(o.sku) << ","
            << o.quantity << ","
            << o.priority << ","
            << o.createdAt << ","
            << orderStatusToString(o.status) << "\n";
    }
    return out.good();
}

bool CsvStorage::loadOrders(const std::string& filepath, std::vector<Order>& outOrders) {
    outOrders.clear();

    std::ifstream in(filepath);
    if (!in.is_open()) {
        std::cerr << "[CsvStorage] Khong mo duoc file de doc: " << filepath << "\n";
        return false;
    }

    std::string line;
    bool isFirstLine = true;
    while (std::getline(in, line)) {
        stripCarriageReturn(line);
        if (line.empty()) continue;

        if (isFirstLine) {
            isFirstLine = false;
            if (line.rfind("orderId,", 0) == 0) continue;
        }

        std::vector<std::string> cols = parseCsvLine(line);
        if (cols.size() < 6) continue;

        try {
            Order o;
            o.orderId = cols[0];
            o.sku = cols[1];
            o.quantity = std::stoi(cols[2]);
            o.priority = std::stoi(cols[3]);
            o.createdAt = std::stoll(cols[4]);

            if (!stringToOrderStatus(cols[5], o.status)) continue;

            if (o.isValid()) {
                outOrders.push_back(o);
            }
        } catch (...) {
            // Bỏ qua dòng bị lỗi định dạng số
        }
    }
    return true;
}
std::vector<Product> CsvStorage::generateMockProducts(size_t count) {
    struct CategoryPool {
        const char* category;
        const char* skuPrefix;
        std::vector<const char*> models;
        long long minPrice;
        long long maxPrice;
    };

    const std::vector<CategoryPool> pools = {
        {"GPU", "GPU", {
            "NVIDIA GeForce RTX 4060 8GB",
            "NVIDIA GeForce RTX 4070 Super 12GB",
            "NVIDIA GeForce RTX 4080 Super 16GB",
            "AMD Radeon RX 7700 XT 12GB",
            "AMD Radeon RX 7800 XT 16GB",
            "ASUS ROG Strix RTX 4070 Ti 12GB"
        }, 7500000, 35000000},
        {"CPU", "CPU", {
            "Intel Core i5-13400F 10C/16T",
            "Intel Core i7-14700K 20C/28T",
            "Intel Core i9-14900K 24C/32T",
            "AMD Ryzen 5 7600X 6C/12T",
            "AMD Ryzen 7 7800X3D 8C/16T",
            "AMD Ryzen 9 7950X 16C/32T"
        }, 4200000, 17500000},
        {"RAM", "RAM", {
            "Kingston Fury Beast DDR5 16GB 5600MHz",
            "Kingston Fury Renegade DDR5 32GB 6000MHz",
            "Corsair Vengeance RGB DDR5 32GB 6000MHz",
            "Corsair Dominator Titanium DDR5 64GB 6400MHz",
            "G.Skill Trident Z5 Neo DDR5 32GB 6000MHz"
        }, 1600000, 6800000},
        {"STORAGE", "STO", {
            "Samsung 990 PRO NVMe 1TB Gen4",
            "Samsung 990 PRO NVMe 2TB Gen4",
            "Samsung 980 PRO NVMe 1TB Gen4",
            "WD Black SN850X NVMe 1TB Gen4",
            "Kingston KC3000 NVMe 2TB Gen4"
        }, 2100000, 6200000},
        {"PERIPHERAL", "PER", {
            "Logitech G Pro X Superlight 2",
            "Logitech G915 TKL Lightspeed",
            "Corsair K70 RGB PRO Mechanical",
            "Razer DeathAdder V3 Pro Wireless",
            "ASUS ROG Swift 27\" 2K 180Hz"
        }, 1800000, 11500000}
    };

    std::vector<Product> products;
    products.reserve(count);

    std::mt19937 rng(42);
    std::uniform_int_distribution<int> stockDist(5, 150);

    for (size_t i = 0; i < count; ++i) {
        const auto& pool = pools[i % pools.size()];
        const char* model = pool.models[(i / pools.size()) % pool.models.size()];

        // Lam tron gia theo buoc 50.000d cho thuc te
        long long steps = (pool.maxPrice - pool.minPrice) / 50000;
        std::uniform_int_distribution<long long> priceStepDist(0, steps);
        long long price = pool.minPrice + priceStepDist(rng) * 50000;

        std::ostringstream skuStream;
        skuStream << pool.skuPrefix << "-" << std::setw(6) << std::setfill('0') << (i + 1);

        Product p;
        p.sku = skuStream.str();
        p.category = pool.category;
        p.name = std::string(model) + " #" + std::to_string(i + 1);
        p.price = price;
        p.stock = stockDist(rng);
        products.push_back(std::move(p));
    }
    return products;
}
