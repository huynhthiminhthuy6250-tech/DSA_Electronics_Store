#include "../../include/core/OrderHeap.hpp"

void OrderHeap::clear() {
    heap_.clear();
    archivedOrders_.clear();
    indexTable_.clear();
    mapActiveCount_ = 0;
}

bool OrderHeap::push(const Order& order) {
    if (!order.isValid()) {
        return false;
    }

    if (findEntry(order.orderId) != nullptr) {
        return false;
    }

    if (order.status == OrderStatus::PENDING) {
        size_t newIdx = heap_.size();
        heap_.push_back(order);
        setIndexMap(order.orderId, newIdx, true);
        siftUp(newIdx);
        return true;
    }

    if (order.status == OrderStatus::PROCESSED || order.status == OrderStatus::CANCELLED) {
        size_t archivedIdx = archivedOrders_.size();
        archivedOrders_.push_back(order);
        setIndexMap(order.orderId, archivedIdx, false);
        return true;
    }

    return false;
}

void OrderHeap::bulkLoad(const std::vector<Order>& orders) {
    clear();

    for (size_t i = 0; i < orders.size(); i++) {
        const Order& order = orders[i];
        if (!order.isValid() || findEntry(order.orderId) != nullptr) {
            continue;
        }

        if (order.status == OrderStatus::PENDING) {
            size_t idx = heap_.size();
            heap_.push_back(order);
            setIndexMap(order.orderId, idx, true);
        }
        else if (order.status == OrderStatus::PROCESSED || order.status == OrderStatus::CANCELLED) {
            size_t idx = archivedOrders_.size();
            archivedOrders_.push_back(order);
            setIndexMap(order.orderId, idx, false);
        }
    }

    for (int i = static_cast<int>(heap_.size()) / 2 - 1; i >= 0; --i) {
        siftDown(static_cast<size_t>(i));
    }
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

    archivedOrders_.push_back(outOrder);
    setIndexMap(outOrder.orderId, archivedOrders_.size() - 1, false);

    size_t lastIdx = heap_.size() - 1;
    if (lastIdx > 0) {
        heap_[0] = heap_[lastIdx];
        setIndexMap(heap_[0].orderId, 0, true);
    }
    heap_.pop_back();

    if (!heap_.empty()) {
        siftDown(0);
    }
    return true;
}

const Order* OrderHeap::findById(const std::string& orderId) const {
    const IndexEntry* entry = findEntry(orderId);
    if (entry == nullptr) {
        return nullptr;
    }
    return entry->inHeap ? &heap_[entry->index] : &archivedOrders_[entry->index];
}

bool OrderHeap::cancelOrder(const std::string& orderId, std::string* outError) {
    if (outError != nullptr) {
        outError->clear();
    }

    const IndexEntry* entry = findEntry(orderId);
    if (entry == nullptr) {
        if (outError != nullptr) {
            *outError = "Khong tim thay don hang";
        }
        return false;
    }

    if (!entry->inHeap) {
        if (outError != nullptr) {
            *outError = "Don hang da duoc xu ly hoac da huy";
        }
        return false;
    }

    size_t pos = entry->index;
    size_t lastPos = heap_.size() - 1;

    Order cancelled = heap_[pos];
    cancelled.status = OrderStatus::CANCELLED;
    archivedOrders_.push_back(cancelled);
    setIndexMap(cancelled.orderId, archivedOrders_.size() - 1, false);

    if (pos < lastPos) {
        heap_[pos] = heap_[lastPos];
        setIndexMap(heap_[pos].orderId, pos, true);
    }
    heap_.pop_back();

    if (pos < heap_.size()) {
        siftUp(pos);
        siftDown(pos);
    }
    return true;
}

bool OrderHeap::updatePriority(const std::string& orderId, int newPriority, std::string* outError) {
    if (outError != nullptr) {
        outError->clear();
    }

    if (newPriority < 1 || newPriority > 3) {
        if (outError != nullptr) {
            *outError = "Muc uu tien khong hop le (chi nhan 1..3)";
        }
        return false;
    }

    const IndexEntry* entry = findEntry(orderId);
    if (entry == nullptr) {
        if (outError != nullptr) {
            *outError = "Khong tim thay don hang";
        }
        return false;
    }

    if (!entry->inHeap) {
        if (outError != nullptr) {
            *outError = "Don hang da duoc xu ly hoac da huy";
        }
        return false;
    }

    size_t pos = entry->index;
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
    std::vector<Order> all;
    all.reserve(heap_.size() + archivedOrders_.size());
    for (size_t i = 0; i < heap_.size(); i++) {
        all.push_back(heap_[i]);
    }
    for (size_t i = 0; i < archivedOrders_.size(); i++) {
        all.push_back(archivedOrders_[i]);
    }
    return all;
}

size_t OrderHeap::hashKey(const std::string& key) const {
    unsigned long long h = 14695981039346656037ULL;
    for (size_t i = 0; i < key.size(); i++) {
        h ^= static_cast<unsigned char>(key[i]);
        h *= 1099511628211ULL;
    }
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    h *= 0xc4ceb9fe1a85ec53ULL;
    h ^= h >> 33;
    return static_cast<size_t>(h);
}

void OrderHeap::rehashIndexTable(size_t newCapacity) {
    std::vector<IndexEntry> oldTable = std::move(indexTable_);
    indexTable_.assign(newCapacity, IndexEntry{});
    mapActiveCount_ = 0;

    for (size_t i = 0; i < oldTable.size(); i++) {
        if (oldTable[i].occupied) {
            size_t startSlot = hashKey(oldTable[i].orderId) % newCapacity;
            for (size_t step = 0; step < newCapacity; step++) {
                size_t slot = (startSlot + step) % newCapacity;
                if (!indexTable_[slot].occupied) {
                    indexTable_[slot].orderId = std::move(oldTable[i].orderId);
                    indexTable_[slot].index = oldTable[i].index;
                    indexTable_[slot].inHeap = oldTable[i].inHeap;
                    indexTable_[slot].occupied = true;
                    mapActiveCount_++;
                    break;
                }
            }
        }
    }
}

void OrderHeap::setIndexMap(const std::string& orderId, size_t idx, bool inHeap) {
    // Kiểm tra khóa đã tồn tại trước khi xét rehash để tránh rehash thừa khi swapNodes
    if (!indexTable_.empty()) {
        size_t cap = indexTable_.size();
        size_t startSlot = hashKey(orderId) % cap;
        for (size_t step = 0; step < cap; step++) {
            size_t slot = (startSlot + step) % cap;
            if (!indexTable_[slot].occupied) {
                break;
            }
            if (indexTable_[slot].orderId == orderId) {
                indexTable_[slot].index = idx;
                indexTable_[slot].inHeap = inHeap;
                return;
            }
        }
    }

    if ((mapActiveCount_ + 1) * 10 >= indexTable_.size() * 7) {
        size_t newCap = indexTable_.empty() ? 16 : indexTable_.size() * 2;
        rehashIndexTable(newCap);
    }

    size_t cap = indexTable_.size();
    size_t startSlot = hashKey(orderId) % cap;
    for (size_t step = 0; step < cap; step++) {
        size_t slot = (startSlot + step) % cap;
        if (!indexTable_[slot].occupied) {
            indexTable_[slot].orderId = orderId;
            indexTable_[slot].index = idx;
            indexTable_[slot].inHeap = inHeap;
            indexTable_[slot].occupied = true;
            mapActiveCount_++;
            return;
        }
    }
}

const OrderHeap::IndexEntry* OrderHeap::findEntry(const std::string& orderId) const {
    if (indexTable_.empty()) {
        return nullptr;
    }

    size_t cap = indexTable_.size();
    size_t startSlot = hashKey(orderId) % cap;

    for (size_t step = 0; step < cap; step++) {
        size_t slot = (startSlot + step) % cap;
        if (!indexTable_[slot].occupied) {
            return nullptr;
        }
        if (indexTable_[slot].orderId == orderId) {
            return &indexTable_[slot];
        }
    }
    return nullptr;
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

    setIndexMap(heap_[i].orderId, i, true);
    setIndexMap(heap_[j].orderId, j, true);
}
