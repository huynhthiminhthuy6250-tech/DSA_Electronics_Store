#pragma once
#include "../models/Product.hpp"
#include <string>
#include <vector>

/**
 * MC1: Hash Table tự cài đặt (Separate Chaining / Open Addressing + Rehash)
 * Người phụ trách: Huỳnh Thị Minh Thùy (25133067)
 */
class HashTable {
public:
    explicit HashTable(size_t initialCapacity = 16);
    ~HashTable();

    // Không cho copy ngầm để tránh lỗi bộ nhớ nếu dùng con trỏ thô
    HashTable(const HashTable&) = delete;
    HashTable& operator=(const HashTable&) = delete;

    // Thêm mới; trả về false nếu sku đã tồn tại hoặc product không hợp lệ
    bool insert(const Product& product);

    // Tra cứu theo sku; trả về con trỏ tới Product hoặc nullptr nếu không thấy
    Product* find(const std::string& sku);
    const Product* find(const std::string& sku) const;

    // Cập nhật thông tin; trả về false nếu không tìm thấy sku
    bool updatePrice(const std::string& sku, long long newPrice);
    bool updateStock(const std::string& sku, int deltaStock);

    // Xóa theo sku; trả về false nếu không tồn tại
    bool remove(const std::string& sku);

    size_t size() const;
    double loadFactor() const;

    // Lấy toàn bộ sản phẩm (dùng khi Persistence save hoặc bulk export)
    std::vector<Product> getAll() const;

private:
    struct Node {
        Product data;
        Node* next;
        explicit Node(const Product& p) : data(p), next(nullptr) {}
    };

    std::vector<Node*> buckets_;
    size_t count_;

    size_t hashKey(const std::string& key) const;
    void rehash(size_t newCapacity);
};
