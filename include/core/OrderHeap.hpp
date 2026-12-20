#pragma once
#include "../models/Order.hpp"
#include <string>
#include <vector>

/**
 * R4: Binary Max-Heap tự cài đặt cho hàng đợi đơn hàng ưu tiên.
 * Kết hợp ánh xạ orderId -> vị trí trong heap để hủy/nâng ưu tiên nhanh.
 * Người phụ trách: Nguyễn Minh Thiên Hoàng (25162039)
 */
class OrderHeap {
public:
    OrderHeap() = default;

    // Thêm đơn hàng mới vào heap
    bool push(const Order& order);

    // Xem đơn có độ ưu tiên cao nhất mà không lấy ra
    const Order* peekMax() const;

    // Lấy và đánh dấu PROCESSED cho đơn ưu tiên cao nhất
    bool popMax(Order& outOrder);

    // Tra cứu / Hủy / Nâng mức ưu tiên theo orderId
    const Order* findById(const std::string& orderId) const;
    bool cancelOrder(const std::string& orderId);
    bool updatePriority(const std::string& orderId, int newPriority);

    size_t size() const;
    bool empty() const;
    std::vector<Order> getAll() const;

private:
    std::vector<Order> heap_;

    // Lưu bảng ánh xạ đơn giản (hoặc tự cài đặt hash map nhỏ orderId -> index)
    struct IndexEntry {
        std::string orderId;
        size_t heapIndex = 0;
        int state = 0; // 0: Trống (EMPTY), 1: Đang chứa (OCCUPIED), 2: Đã xóa (DELETED)
    };

    std::vector<IndexEntry> indexTable_;
    size_t mapActiveCount_ = 0;
    size_t mapUsedSlots_ = 0;

    size_t hashKey(const std::string& key) const;
    void rehashIndexTable(size_t newCapacity);
    void setIndexMap(const std::string& orderId, size_t heapIdx);
    void removeIndexMap(const std::string& orderId);
    // Lưu ý: tuyệt đối không dùng std::unordered_map hay std::priority_queue
    int findIndex(const std::string& orderId) const;

    // Trả về true nếu a có độ ưu tiên cao hơn b (priority lớn hơn, hoặc bằng thì createdAt nhỏ hơn)
    static bool higherPriority(const Order& a, const Order& b);

    void siftUp(size_t index);
    void siftDown(size_t index);
    void swapNodes(size_t i, size_t j);
};
