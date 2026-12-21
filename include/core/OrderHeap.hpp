#pragma once
#include "../models/Order.hpp"
#include <string>
#include <vector>

/**
 * R4: Binary Max-Heap tự cài đặt cho hàng đợi đơn hàng ưu tiên.
 * Kết hợp ánh xạ orderId -> vị trí trong heap để hủy/nâng ưu tiên nhanh.
 * Người phụ trách: Hà minh đức()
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

    // Nạp hàng loạt bằng Floyd's Heapify O(M) và xóa sạch dữ liệu
    void bulkLoad(const std::vector<Order>& orders);
    void clear();

    // Tra cứu / Hủy / Nâng mức ưu tiên theo orderId
    const Order* findById(const std::string& orderId) const;
    bool cancelOrder(const std::string& orderId, std::string* outError = nullptr);
    bool updatePriority(const std::string& orderId, int newPriority, std::string* outError = nullptr);

    size_t size() const;
    bool empty() const;
    std::vector<Order> getAll() const;

private:
    std::vector<Order> heap_;
    std::vector<Order> archivedOrders_;

    // Bảng băm ánh xạ chỉ chèn (không xóa, không dùng Tombstone): orderId -> (index, inHeap)
    struct IndexEntry {
        std::string orderId;
        size_t index = 0;
        bool occupied = false;
        bool inHeap = true;
    };

    std::vector<IndexEntry> indexTable_;
    size_t mapActiveCount_ = 0;

    size_t hashKey(const std::string& key) const;
    void rehashIndexTable(size_t newCapacity);
    void setIndexMap(const std::string& orderId, size_t idx, bool inHeap);
    // Lưu ý: tuyệt đối không dùng std::unordered_map hay std::priority_queue
    const IndexEntry* findEntry(const std::string& orderId) const;

    // Trả về true nếu a có độ ưu tiên cao hơn b (priority lớn hơn, hoặc bằng thì createdAt nhỏ hơn)
    static bool higherPriority(const Order& a, const Order& b);

    void siftUp(size_t index);
    void siftDown(size_t index);
    void swapNodes(size_t i, size_t j);
};
