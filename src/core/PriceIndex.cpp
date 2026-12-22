#include "../../include/core/PriceIndex.hpp"
#include <cstddef>
#include <string>
#include <utility>
#include <vector>
#include <iostream>
namespace {

// Quy tắc phá vỡ đồng hạng (Tie-breaking) của MC2:
// 1. Ưu tiên price nhỏ hơn trước (tăng dần theo giá)
// 2. Nếu bằng price - ưu tiên sku nhỏ hơn theo thứ tự từ điển
bool isEntryLessOrEqual(const PriceIndex::Entry& a, const PriceIndex::Entry& b) {
    if (a.price != b.price) {
        return a.price < b.price;
    }
    return a.sku <= b.sku;
}

bool isEntryStrictlyLess(const PriceIndex::Entry& a, const PriceIndex::Entry& b) {
    if (a.price != b.price) {
        return a.price < b.price;
    }
    return a.sku < b.sku;
}

} 

// 1. MERGE SORT & BINARY SEARCH 

void PriceIndex::merge(int left, int mid, int right) {
    if (left >= mid + 1 || mid + 1 > right) {
        return;
    }

    std::vector<Entry> temp;
    temp.reserve(static_cast<std::size_t>(right - left + 1));

    int i = left;
    int j = mid + 1;

    while (i <= mid && j <= right) {
        if (isEntryLessOrEqual(items_[i], items_[j])) {
            temp.push_back(items_[i]);
            ++i;
        } else {
            temp.push_back(items_[j]);
            ++j;
        }
    }

    while (i <= mid) {
        temp.push_back(items_[i]);
        ++i;
    }

    while (j <= right) {
        temp.push_back(items_[j]);
        ++j;
    }

    for (std::size_t k = 0; k < temp.size(); ++k) {
        items_[left + static_cast<int>(k)] = temp[k];
    }
}

void PriceIndex::mergeSort(int left, int right) {
    if (left >= right) {
        return;
    }
    int mid = left + (right - left) / 2;
    mergeSort(left, mid);
    mergeSort(mid + 1, right);
    merge(left, mid, right);
}

int PriceIndex::lowerBound(long long targetPrice) const {
    int left = 0;
    int right = static_cast<int>(items_.size());
    while (left < right) {
        int mid = left + (right - left) / 2;
        if (items_[mid].price < targetPrice) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

int PriceIndex::upperBound(long long targetPrice) const {
    int left = 0;
    int right = static_cast<int>(items_.size());
    while (left < right) {
        int mid = left + (right - left) / 2;
        if (items_[mid].price <= targetPrice) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }
    return left;
}

// 2. BULK LOAD & ĐỒNG BỘ XUNG ĐỘT VỚI MC1 

void PriceIndex::bulkLoad(const std::vector<Product>& products) {
    items_.clear();
    items_.reserve(products.size());

    for (const auto& product : products) {
        items_.push_back(Entry{product.price, product.sku});
    }

    if (!items_.empty()) {
        mergeSort(0, static_cast<int>(items_.size()) - 1);
    }
}

void PriceIndex::insert(const std::string& sku, long long price) {
    if (sku.empty() || price <= 0) {
        return;
    }

    Entry target{price, sku};

    int left = 0;
    int right = static_cast<int>(items_.size());
    while (left < right) {
        int mid = left + (right - left) / 2;
        if (isEntryStrictlyLess(items_[mid], target)) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }

    if (left < static_cast<int>(items_.size()) &&
        items_[left].price == price &&
        items_[left].sku == sku) {
        return;
    }

    items_.insert(items_.begin() + left, target);
}

bool PriceIndex::remove(const std::string& sku, long long oldPrice) {
    if (sku.empty() || oldPrice <= 0 || items_.empty()) {
        return false;
    }

    Entry target{oldPrice, sku};

    int left = 0;
    int right = static_cast<int>(items_.size());
    while (left < right) {
        int mid = left + (right - left) / 2;
        if (isEntryStrictlyLess(items_[mid], target)) {
            left = mid + 1;
        } else {
            right = mid;
        }
    }

    if (left < static_cast<int>(items_.size()) &&
        items_[left].price == oldPrice &&
        items_[left].sku == sku) {
        items_.erase(items_.begin() + left);
        return true;
    }

    int start = lowerBound(oldPrice);
    int end = upperBound(oldPrice);
    for (int i = start; i < end; ++i) {
        if (items_[i].sku == sku) {
            items_.erase(items_.begin() + i);
            return true;
        }
    }

    return false;
}

bool PriceIndex::updatePrice(const std::string& sku, long long oldPrice, long long newPrice) {
    if (sku.empty() || oldPrice <= 0 || newPrice <= 0) {
        return false;
    }

    if (oldPrice == newPrice) {
        int start = lowerBound(oldPrice);
        int end = upperBound(oldPrice);
        for (int i = start; i < end; ++i) {
            if (items_[i].sku == sku) {
                return true;
            }
        }
        return false;
    }

    if (!remove(sku, oldPrice)) {
        return false;
    }

    insert(sku, newPrice);
    return true;
}


// 3. TRUY VẤN KHOẢNG GIÁ MC2


std::vector<std::string> PriceIndex::rangeQuery(long long minPrice, long long maxPrice) const {
    if (minPrice <= 0 || maxPrice <= 0 || minPrice > maxPrice) {
        return {};
    }

    std::vector<std::string> result;
    if (items_.empty()) {
        return result;
    }

    int startIdx = lowerBound(minPrice);
    int endIdx = upperBound(maxPrice);

    if (startIdx >= endIdx) {
        return result;
    }

    result.reserve(static_cast<std::size_t>(endIdx - startIdx));
    for (int i = startIdx; i < endIdx; ++i) {
        result.push_back(items_[i].sku);
    }

    return result;
}

std::size_t PriceIndex::size() const {
    return items_.size();
}
