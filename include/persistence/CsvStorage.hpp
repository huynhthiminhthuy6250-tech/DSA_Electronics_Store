#pragma once
#include "../models/Product.hpp"
#include "../models/Order.hpp"
#include <string>
#include <vector>

/**
 * Tầng Persistence: Chỉ nạp dữ liệu khi khởi động và lưu dữ liệu khi tắt.
 * Tuyệt đối KHÔNG trả lời truy vấn thay cho tầng DSA Core.
 * Người phụ trách: Hà Minh Đức (25110186)
 */
class CsvStorage {
public:
    static bool loadProducts(const std::string& filepath, std::vector<Product>& outProducts);
    static bool saveProducts(const std::string& filepath, const std::vector<Product>& products);

    static bool loadOrders(const std::string& filepath, std::vector<Order>& outOrders);
    static bool saveOrders(const std::string& filepath, const std::vector<Order>& orders);

    // Bộ sinh dữ liệu giả lập cho Benchmark (10.000 và 100.000 bản ghi)
    static std::vector<Product> generateMockProducts(size_t count);
};
