#include "../../include/core/OrderHeap.hpp"

bool OrderHeap::push(const Order& order) {
    if (!order.isValid()) {
        return false;
    }

    if (findIndex(order.orderId) != -1) {
        return false;
    }

    size_t newIdx = heap_.size();
    heap_.push_back(order);
    setIndexMap(order.orderId, newIdx);

    siftUp(newIdx);
    return true;
}

const Order* OrderHeap::peekMax() const {
    if (heap_.empty()) {
        return nullptr;
    }
    return &heap_[0];
}

bool OrderHeap::popMax(Order& outOrder) {
    if (heap_.empty()) {
        return false;
    }

    outOrder = heap_[0];
    outOrder.status = OrderStatus::PROCESSED;

    removeIndexMap(outOrder.orderId);

    size_t lastIdx = heap_.size() - 1;
    if (lastIdx > 0) {
        heap_[0] = heap_[lastIdx];
        setIndexMap(heap_[0].orderId, 0);
    }
    heap_.pop_back();

    if (!heap_.empty()) {
        siftDown(0);
    }
    return true;
}

const Order* OrderHeap::findById(const std::string& orderId) const {
    int idx = findIndex(orderId);
    if (idx == -1) {
        return nullptr;
    }
    return &heap_[idx];
}

bool OrderHeap::cancelOrder(const std::string& orderId) {
    int idx = findIndex(orderId);
    if (idx == -1) {
        return false;
    }

    size_t pos = static_cast<size_t>(idx);
    size_t lastPos = heap_.size() - 1;

    removeIndexMap(orderId);

    if (pos == lastPos) {
        heap_.pop_back();
    }
    else {
        heap_[pos] = heap_[lastPos];
        setIndexMap(heap_[pos].orderId, pos);
        heap_.pop_back();

        siftUp(pos);
        siftDown(pos);
    }
    return true;
}

bool OrderHeap::updatePriority(const std::string& orderId, int newPriority) {
    if (newPriority < 1 || newPriority > 3) {
        return false;
    }

    int idx = findIndex(orderId);
    if (idx == -1) {
        return false;
    }

    size_t pos = static_cast<size_t>(idx);
    int oldPriority = heap_[pos].priority;
    heap_[pos].priority = newPriority;

    if (newPriority > oldPriority) {
        siftUp(pos);
    }
    else if (newPriority < oldPriority) {
        siftDown(pos);
    }
    return true;
}

size_t OrderHeap::size() const {
    return heap_.size();
}

bool OrderHeap::empty() const {
    return heap_.empty();
}

std::vector<Order> OrderHeap::getAll() const {
    return heap_;
}

size_t OrderHeap::hashKey(const std::string& key) const {
    size_t hash = 0;
    for (size_t i = 0; i < key.size(); i++) {
        hash = hash * 31 + static_cast<unsigned char>(key[i]);
    }
    return hash;
}

void OrderHeap::rehashIndexTable(size_t newCapacity) {
    std::vector<IndexEntry> oldTable = indexTable_;
    indexTable_.assign(newCapacity, IndexEntry{});
    mapActiveCount_ = 0;
    mapUsedSlots_ = 0;

    for (size_t i = 0; i < oldTable.size(); i++) {
        if (oldTable[i].state == 1) {
            setIndexMap(oldTable[i].orderId, oldTable[i].heapIndex);
        }
    }
}

void OrderHeap::setIndexMap(const std::string& orderId, size_t heapIdx) {
    if ((mapUsedSlots_ + 1) * 10 >= indexTable_.size() * 7) {
        size_t newCap = indexTable_.empty() ? 16 : indexTable_.size() * 2;
        rehashIndexTable(newCap);
    }

    size_t cap = indexTable_.size();
    size_t startSlot = hashKey(orderId) % cap;
    int firstDeleted = -1;

    for (size_t step = 0; step < cap; step++) {
        size_t slot = (startSlot + step) % cap;
        if (indexTable_[slot].state == 1) {
            if (indexTable_[slot].orderId == orderId) {
                indexTable_[slot].heapIndex = heapIdx;
                return;
            }
        }
        else if (indexTable_[slot].state == 2) {
            if (firstDeleted == -1) {
                firstDeleted = static_cast<int>(slot);
            }
        }
        else {
            size_t targetSlot = (firstDeleted != -1) ? static_cast<size_t>(firstDeleted) : slot;
            if (firstDeleted == -1) {
                mapUsedSlots_++;
            }
            indexTable_[targetSlot].orderId = orderId;
            indexTable_[targetSlot].heapIndex = heapIdx;
            indexTable_[targetSlot].state = 1;
            mapActiveCount_++;
            return;
        }
    }
}

void OrderHeap::removeIndexMap(const std::string& orderId) {
    if (indexTable_.empty()) {
        return;
    }

    size_t cap = indexTable_.size();
    size_t startSlot = hashKey(orderId) % cap;

    for (size_t step = 0; step < cap; step++) {
        size_t slot = (startSlot + step) % cap;
        if (indexTable_[slot].state == 0) {
            return;
        }
        if (indexTable_[slot].state == 1 && indexTable_[slot].orderId == orderId) {
            indexTable_[slot].state = 2; 
            indexTable_[slot].orderId.clear();
            mapActiveCount_--;
            return;
        }
    }
}

int OrderHeap::findIndex(const std::string& orderId) const {
    if (indexTable_.empty()) {
        return -1;
    }

    size_t cap = indexTable_.size();
    size_t startSlot = hashKey(orderId) % cap;

    for (size_t step = 0; step < cap; step++) {
        size_t slot = (startSlot + step) % cap;
        if (indexTable_[slot].state == 0) {
            return -1;
        }
        if (indexTable_[slot].state == 1 && indexTable_[slot].orderId == orderId) {
            return static_cast<int>(indexTable_[slot].heapIndex);
        }
    }
    return -1;
}

bool OrderHeap::higherPriority(const Order& a, const Order& b) {
    if (a.priority != b.priority) {
        return a.priority > b.priority;
    }
    if (a.createdAt != b.createdAt) {
        return a.createdAt < b.createdAt;
    }
    return a.orderId < b.orderId;
}

void OrderHeap::siftUp(size_t index) {
    while (index > 0) {
        size_t parent = (index - 1) / 2;
        if (higherPriority(heap_[index], heap_[parent])) {
            swapNodes(index, parent);
            index = parent;
        }
        else {
            break;
        }
    }
}

void OrderHeap::siftDown(size_t index) {
    size_t n = heap_.size();
    while (true) {
        size_t largest = index;
        size_t left = 2 * index + 1;
        size_t right = 2 * index + 2;

        if (left < n && higherPriority(heap_[left], heap_[largest])) {
            largest = left;
        }
        if (right < n && higherPriority(heap_[right], heap_[largest])) {
            largest = right;
        }

        if (largest != index) {
            swapNodes(index, largest);
            index = largest;
        }
        else {
            break;
        }
    }
}

void OrderHeap::swapNodes(size_t i, size_t j) {
    Order temp = heap_[i];
    heap_[i] = heap_[j];
    heap_[j] = temp;

    setIndexMap(heap_[i].orderId, i);
    setIndexMap(heap_[j].orderId, j);
}
