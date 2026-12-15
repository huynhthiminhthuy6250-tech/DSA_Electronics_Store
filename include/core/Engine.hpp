#pragma once
#include "HashTable.hpp"
#include "PriceIndex.hpp"
#include "Trie.hpp"
#include "OrderHeap.hpp"
#include "UndoStack.hpp"
#include <string>
#include <vector>

/**
 * Tầng DSA Core: Điều phối toàn bộ thao tác MC1, MC2, R3, R4, R5
 * và đảm bảo đồng bộ giữa các cấu trúc dữ liệu (giải quyết xung đột MC1 <-> MC2).
 * Người phụ trách: Huỳnh Thị Minh Thùy (25133067) & Nguyễn Văn Cường (25133011)
 */
class Engine {
public:
    Engine() = default;

    // Nạp dữ liệu hàng loạt lúc khởi động (từ Persistence)
    void bulkLoadProducts(const std::vector<Product>& products);
    void bulkLoadOrders(const std::vector<Order>& orders);

    // MC1: Tra cứu & cập nhật sản phẩm theo SKU
    bool addProduct(const Product& product, bool recordUndo = true);
    const Product* getProductBySku(const std::string& sku) const;
    bool updateProductPrice(const std::string& sku, long long newPrice, bool recordUndo = true);
    bool updateProductStock(const std::string& sku, int deltaStock, bool recordUndo = true);
    bool removeProduct(const std::string& sku, bool recordUndo = true);

    // MC2: Truy vấn khoảng giá có thứ tự [minPrice, maxPrice]
    std::vector<Product> filterByPriceRange(long long minPrice, long long maxPrice) const;

    // R3: Gợi ý tên sản phẩm theo tiền tố
    std::vector<Product> autocompleteByName(const std::string& prefix, size_t limit = 10) const;

    // R4: Quản lý & điều phối đơn hàng ưu tiên
    bool createOrder(const Order& order);
    bool processNextOrder(Order& outOrder);
    const Order* findOrder(const std::string& orderId) const;
    bool cancelOrder(const std::string& orderId);
    bool upgradeOrderPriority(const std::string& orderId, int newPriority);

    // R5: Hoàn tác thao tác kho gần nhất
    bool undoLastProductAction(std::string& outMessage);

    // Hỗ trợ Persistence lưu dữ liệu khi tắt chương trình
    std::vector<Product> exportAllProducts() const;
    std::vector<Order> exportAllOrders() const;

private:
    HashTable productTable_;
    PriceIndex priceIndex_;
    Trie nameTrie_;
    OrderHeap orderHeap_;
    UndoStack undoStack_;
};
