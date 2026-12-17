#include "../../include/persistence/CsvStorage.hpp"
#include <fstream>
#include <iostream>
#include <random>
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
    std::vector<Product> products;
    products.reserve(count);

    std::mt19937_64 rng(202612);

    const std::vector<std::string> categories = {
        "CPU", "GPU", "RAM", "Storage", "Peripheral", "Game"
    };
    const std::vector<std::string> prefixes = {
        "AMD Ryzen 5", "AMD Ryzen 7", "Intel Core i5", "Intel Core i7",
        "NVIDIA GeForce RTX 4060", "NVIDIA GeForce RTX 4070", "NVIDIA GeForce RTX 4080",
        "Kingston Fury Beast DDR5", "Corsair Vengeance RGB",
        "Samsung 990 PRO NVMe", "WD Black SN850X",
        "Logitech G Pro X", "Keychron Q1 Pro",
        "Cyberpunk 2077", "Elden Ring Shadow", "Black Myth Wukong"
    };
    const std::vector<std::string> variants = {
        "Standard Edition", "OC Gaming 8GB", "OC Gaming 12GB", "Pro White",
        "16GB 5600MHz", "32GB 6000MHz", "1TB Gen4", "2TB Gen4",
        "Wireless Black", "Deluxe Key"
    };

    std::uniform_int_distribution<size_t> catDist(0, categories.size() - 1);
    std::uniform_int_distribution<size_t> prefDist(0, prefixes.size() - 1);
    std::uniform_int_distribution<size_t> varDist(0, variants.size() - 1);
    std::uniform_int_distribution<long long> priceStepDist(5, 1000);
    std::uniform_int_distribution<int> stockDist(5, 500);

    for (size_t i = 1; i <= count; ++i) {
        size_t catIdx = catDist(rng);
        char skuBuf[32];
        std::snprintf(skuBuf, sizeof(skuBuf), "%s-%06zu", categories[catIdx].substr(0, 3).c_str(), i);

        Product p;
        p.sku = skuBuf;
        p.name = prefixes[prefDist(rng)] + " " + variants[varDist(rng)] + " #" + std::to_string(i % 200);
        p.category = categories[catIdx];
        p.price = priceStepDist(rng) * 50000LL;
        p.stock = stockDist(rng);
        products.push_back(p);
    }
    return products;
}
