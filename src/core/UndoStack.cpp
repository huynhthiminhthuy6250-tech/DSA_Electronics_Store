#include "../../include/core/UndoStack.hpp"

UndoStack::UndoStack(size_t maxCapacity)
    : maxCapacity_(maxCapacity), start_(0), count_(0) {
    data_.resize(maxCapacity_);
}

void UndoStack::push(const UndoRecord& record) {
    if (maxCapacity_ == 0) {
        return;
    }

    size_t writeIdx = (start_ + count_) % maxCapacity_;
    data_[writeIdx] = record;

    if (count_ < maxCapacity_) {
        count_++;
    }
    else {
        start_ = (start_ + 1) % maxCapacity_;
    }
}

bool UndoStack::pop(UndoRecord& outRecord) {
    if (count_ == 0) {
        return false;
    }

    count_--;
    size_t topIdx = (start_ + count_) % maxCapacity_;
    outRecord = data_[topIdx];
    return true;
}

bool UndoStack::empty() const {
    return count_ == 0;
}

size_t UndoStack::size() const {
    return count_;
}

void UndoStack::clear() {
    start_ = 0;
    count_ = 0;
}
