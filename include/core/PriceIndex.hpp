#pragma once
#include "../models/Product.hpp"
#include <string>
#include <vector>

/**
 * MC2: Chỉ mục theo giá (Sorted Dynamic Array + MergeSort + Binary Search)
 * Hỗ trợ đồng bộ xung đột MC1 <-> MC2 khi giá thay đổi.
 * Người phụ trách: Nguyễn Văn Cường (25133011)
 */
class PriceIndex {
public:
    struct Entry {
        long long price;
        std::string sku;
    };

    PriceIndex() = default;

    // Nạp hàng loạt rồi sắp xếp bằng MergeSort tự cài đặt: O(N log N)
    void bulkLoad(const std::vector<Product>& products);

    // Thêm / Xóa / Cập nhật giá (giữ nguyên thứ tự tăng dần theo price)
    void insert(const std::string& sku, long long price);
    bool remove(const std::string& sku, long long oldPrice);
    bool updatePrice(const std::string& sku, long long oldPrice, long long newPrice);

    // Truy vấn khoảng giá [minPrice, maxPrice] tăng dần theo price
    // Trả về danh sách sku khớp (sau đó Engine tra cứu chi tiết qua HashTable)
    std::vector<std::string> rangeQuery(long long minPrice, long long maxPrice) const;

    size_t size() const;

private:
    std::vector<Entry> items_;

    // Tự cài đặt MergeSort & Binary Search (không dùng std::sort / std::lower_bound)
    void mergeSort(int left, int right);
    void merge(int left, int mid, int right);
    int lowerBound(long long targetPrice) const;
    int upperBound(long long targetPrice) const;
};
