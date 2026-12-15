#pragma once
#include <string>

enum class OrderStatus {
    PENDING,
    PROCESSED,
    CANCELLED
};

struct Order {
    std::string orderId;                   // Khóa chính duy nhất
    std::string sku;                       // Mã sản phẩm đặt mua
    int quantity = 0;                      // Số lượng > 0
    int priority = 1;                      // 1 = Thường, 2 = Ưu tiên, 3 = Hỏa tốc/VIP
    long long createdAt = 0;               // Timestamp (epoch seconds/ms)
    OrderStatus status = OrderStatus::PENDING;

    bool isValid() const {
        return !orderId.empty() && !sku.empty() && quantity > 0 &&
               (priority >= 1 && priority <= 3);
    }
};
