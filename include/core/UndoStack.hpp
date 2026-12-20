#pragma once
#include "../models/Product.hpp"
#include <string>
#include <vector>

/**
 * R5: Stack tự cài đặt cho chức năng Hoàn tác (Undo) thao tác kho gần nhất
 * Người phụ trách: Nguyễn Minh Thiên Hoàng (25162039)
 */
enum class ActionType {
    ADD_PRODUCT,
    UPDATE_PRICE,
    UPDATE_STOCK,
    REMOVE_PRODUCT
};

struct UndoRecord {
    ActionType type;
    Product previousState; // Trạng thái trước khi thao tác
    std::string targetSku;
};

class UndoStack {
public:
    explicit UndoStack(size_t maxCapacity = 100);

    void push(const UndoRecord& record);
    bool pop(UndoRecord& outRecord);
    bool empty() const;
    size_t size() const;
    void clear();

private:
    std::vector<UndoRecord> data_;
    size_t maxCapacity_;
    size_t start_ = 0;
    size_t count_ = 0;
};
