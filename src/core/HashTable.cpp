#include "core/HashTable.hpp"
#include <utility>

HashTable::HashTable(size_t initialCapacity) : count_(0) {
    if (initialCapacity < 1) {
        initialCapacity = 16;
    }
    buckets_.assign(initialCapacity, nullptr);
}

HashTable::~HashTable() {
    for (Node* head : buckets_) {
        Node* curr = head;
        while (curr != nullptr) {
            Node* nextNode = curr->next;
            delete curr;
            curr = nextNode;
        }
    }
    buckets_.clear();
    count_ = 0;
}

size_t HashTable::hashKey(const std::string& key) const {
    // Hàm băm FNV-1a (64-bit) tự cài đặt, phân bố đều cho chuỗi SKU
    unsigned long long hash = 14695981039346656037ULL;
    for (unsigned char c : key) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }
    return static_cast<size_t>(hash % buckets_.size());
}

void HashTable::rehash(size_t newCapacity) {
    if (newCapacity <= buckets_.size()) {
        return;
    }

    std::vector<Node*> oldBuckets = std::move(buckets_);
    buckets_.assign(newCapacity, nullptr);

    // Chuyển lại toàn bộ Node cũ sang mảng bucket mới (không cấp phát Node mới)
    for (Node* head : oldBuckets) {
        Node* curr = head;
        while (curr != nullptr) {
            Node* nextNode = curr->next;
            size_t newIdx = hashKey(curr->data.sku);
            curr->next = buckets_[newIdx];
            buckets_[newIdx] = curr;
            curr = nextNode;
        }
    }
}

bool HashTable::insert(const Product& product) {
    if (!product.isValid()) {
        return false;
    }
    if (find(product.sku) != nullptr) {
        return false; // Không cho phép trùng SKU
    }

    // Nếu hệ số tải > 0.75 thì nhân đôi số bucket để giữ tốc độ O(1) trung bình
    if (static_cast<double>(count_ + 1) / static_cast<double>(buckets_.size()) > 0.75) {
        rehash(buckets_.size() * 2);
    }

    size_t idx = hashKey(product.sku);
    Node* newNode = new Node(product);
    newNode->next = buckets_[idx];
    buckets_[idx] = newNode;
    ++count_;
    return true;
}

Product* HashTable::find(const std::string& sku) {
    if (sku.empty() || buckets_.empty()) {
        return nullptr;
    }
    size_t idx = hashKey(sku);
    Node* curr = buckets_[idx];
    while (curr != nullptr) {
        if (curr->data.sku == sku) {
            return &(curr->data);
        }
        curr = curr->next;
    }
    return nullptr;
}

const Product* HashTable::find(const std::string& sku) const {
    if (sku.empty() || buckets_.empty()) {
        return nullptr;
    }
    size_t idx = hashKey(sku);
    const Node* curr = buckets_[idx];
    while (curr != nullptr) {
        if (curr->data.sku == sku) {
            return &(curr->data);
        }
        curr = curr->next;
    }
    return nullptr;
}

bool HashTable::updatePrice(const std::string& sku, long long newPrice) {
    if (newPrice <= 0) {
        return false;
    }
    Product* p = find(sku);
    if (p == nullptr) {
        return false;
    }
    p->price = newPrice;
    return true;
}

bool HashTable::updateStock(const std::string& sku, int deltaStock) {
    Product* p = find(sku);
    if (p == nullptr) {
        return false;
    }
    if (p->stock + deltaStock < 0) {
        return false; // Edge case: không cho tồn kho âm
    }
    p->stock += deltaStock;
    return true;
}

bool HashTable::remove(const std::string& sku) {
    if (sku.empty() || buckets_.empty()) {
        return false;
    }
    size_t idx = hashKey(sku);
    Node* curr = buckets_[idx];
    Node* prev = nullptr;

    while (curr != nullptr) {
        if (curr->data.sku == sku) {
            if (prev == nullptr) {
                buckets_[idx] = curr->next;
            } else {
                prev->next = curr->next;
            }
            delete curr;
            --count_;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

size_t HashTable::size() const {
    return count_;
}

double HashTable::loadFactor() const {
    if (buckets_.empty()) {
        return 0.0;
    }
    return static_cast<double>(count_) / static_cast<double>(buckets_.size());
}

std::vector<Product> HashTable::getAll() const {
    std::vector<Product> result;
    result.reserve(count_);
    for (const Node* head : buckets_) {
        const Node* curr = head;
        while (curr != nullptr) {
            result.push_back(curr->data);
            curr = curr->next;
        }
    }
    return result;
}