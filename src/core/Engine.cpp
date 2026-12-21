#include "core/Engine.hpp"

void Engine::bulkLoadProducts(const std::vector<Product>& products) {
    std::vector<Product> loaded;
    loaded.reserve(products.size());

    for (const Product& p : products) {
        if (productTable_.insert(p)) {
            nameTrie_.insert(p.name, p.sku);
            loaded.push_back(p);
        }
    }
    priceIndex_.bulkLoad(loaded);
    undoStack_.clear();
}

void Engine::bulkLoadOrders(const std::vector<Order>& orders) {
    for (const Order& o : orders) {
        orderHeap_.push(o);
    }
}

bool Engine::addProduct(const Product& product, bool recordUndo) {
    if (!productTable_.insert(product)) {
        return false;
    }
    // Đồng bộ sang MC2 (PriceIndex) và R3 (Trie)
    priceIndex_.insert(product.sku, product.price);
    nameTrie_.insert(product.name, product.sku);

    if (recordUndo) {
        undoStack_.push({ActionType::ADD_PRODUCT, product, product.sku});
    }
    return true;
}

const Product* Engine::getProductBySku(const std::string& sku) const {
    return productTable_.find(sku);
}

bool Engine::updateProductPrice(const std::string& sku, long long newPrice, bool recordUndo) {
    if (newPrice <= 0) {
        return false;
    }
    const Product* existing = productTable_.find(sku);
    if (existing == nullptr) {
        return false;
    }

    Product oldCopy = *existing; // Lưu trạng thái cũ trước khi sửa
    if (!productTable_.updatePrice(sku, newPrice)) {
        return false;
    }

    // Giải quyết xung đột MC1 <-> MC2: cập nhật lại vị trí giá trong PriceIndex
    priceIndex_.updatePrice(sku, oldCopy.price, newPrice);

    if (recordUndo) {
        undoStack_.push({ActionType::UPDATE_PRICE, oldCopy, sku});
    }
    return true;
}

bool Engine::updateProductStock(const std::string& sku, int deltaStock, bool recordUndo) {
    const Product* existing = productTable_.find(sku);
    if (existing == nullptr) {
        return false;
    }

    Product oldCopy = *existing;
    if (!productTable_.updateStock(sku, deltaStock)) {
        return false;
    }

    if (recordUndo) {
        undoStack_.push({ActionType::UPDATE_STOCK, oldCopy, sku});
    }
    return true;
}

bool Engine::removeProduct(const std::string& sku, bool recordUndo) {
    // Quy tắc toàn vẹn 2.3: Không cho xóa nếu đang có đơn hàng PENDING tham chiếu tới sku này
    std::vector<Order> allOrders = orderHeap_.getAll();
    for (const Order& o : allOrders) {
        if (o.sku == sku && o.status == OrderStatus::PENDING) {
            return false;
        }
    }

    const Product* existing = productTable_.find(sku);
    if (existing == nullptr) {
        return false;
    }

    Product oldCopy = *existing;
    if (!productTable_.remove(sku)) {
        return false;
    }

    // Đồng bộ xóa ở PriceIndex và Trie
    priceIndex_.remove(sku, oldCopy.price);
    nameTrie_.remove(oldCopy.name, sku);

    if (recordUndo) {
        undoStack_.push({ActionType::REMOVE_PRODUCT, oldCopy, sku});
    }
    return true;
}

std::vector<Product> Engine::filterByPriceRange(long long minPrice, long long maxPrice) const {
    if (minPrice <= 0 || maxPrice <= 0 || minPrice > maxPrice) {
        return {};
    }

    std::vector<std::string> skus = priceIndex_.rangeQuery(minPrice, maxPrice);
    std::vector<Product> result;
    result.reserve(skus.size());

    for (const std::string& sku : skus) {
        const Product* p = productTable_.find(sku);
        if (p != nullptr) {
            result.push_back(*p);
        }
    }
    return result;
}

std::vector<Product> Engine::autocompleteByName(const std::string& prefix, size_t limit) const {
    if (prefix.empty() || limit == 0) {
        return {};
    }

    std::vector<std::string> skus = nameTrie_.searchPrefix(prefix, limit);
    std::vector<Product> result;
    result.reserve(skus.size());

    for (const std::string& sku : skus) {
        const Product* p = productTable_.find(sku);
        if (p != nullptr) {
            result.push_back(*p);
        }
    }
    return result;
}

bool Engine::createOrder(const Order& order) {
    if (!order.isValid() || order.status != OrderStatus::PENDING) {
        return false;
    }

    // Quy tắc toàn vẹn 2.3: Kiểm tra sản phẩm tồn tại và đủ tồn kho
    const Product* p = productTable_.find(order.sku);
    if (p == nullptr || p->stock < order.quantity) {
        return false;
    }

    if (!orderHeap_.push(order)) {
        return false;
    }

    // Tạm giữ tồn kho ngay khi tạo đơn
    productTable_.updateStock(order.sku, -order.quantity);
    return true;
}

bool Engine::processNextOrder(Order& outOrder) {
    // Tồn kho đã trừ lúc tạo đơn, nên khi xử lý không trừ lại
    return orderHeap_.popMax(outOrder);
}

const Order* Engine::findOrder(const std::string& orderId) const {
    return orderHeap_.findById(orderId);
}

bool Engine::cancelOrder(const std::string& orderId) {
    const Order* existing = orderHeap_.findById(orderId);
    if (existing == nullptr || existing->status != OrderStatus::PENDING) {
        return false;
    }

    std::string sku = existing->sku;
    int qty = existing->quantity;

    if (!orderHeap_.cancelOrder(orderId)) {
        return false;
    }

    // Quy tắc toàn vẹn 2.3: Hoàn trả lại tồn kho khi hủy đơn
    productTable_.updateStock(sku, qty);
    return true;
}

bool Engine::upgradeOrderPriority(const std::string& orderId, int newPriority) {
    if (newPriority < 1 || newPriority > 3) {
        return false;
    }
    return orderHeap_.updatePriority(orderId, newPriority);
}

bool Engine::undoLastProductAction(std::string& outMessage) {
    UndoRecord rec;
    if (!undoStack_.pop(rec)) {
        outMessage = "Khong co thao tac nao de hoan tac.";
        return false;
    }

    switch (rec.type) {
        case ActionType::ADD_PRODUCT: {
            // Hoàn tác lệnh Thêm = Xóa sản phẩm đó (chặn nếu đã có đơn PENDING)
            if (!removeProduct(rec.targetSku, false)) {
                undoStack_.push(rec);
                outMessage = "Khong the hoan tac them san pham vi da phat sinh don hang PENDING.";
                return false;
            }
            outMessage = "Da hoan tac: Xoa san pham vua them (" + rec.targetSku + ").";
            return true;
        }
        case ActionType::UPDATE_PRICE: {
            if (!updateProductPrice(rec.targetSku, rec.previousState.price, false)) {
                undoStack_.push(rec);
                outMessage = "Khong the hoan tac gia cho san pham (" + rec.targetSku + ").";
                return false;
            }
            outMessage = "Da hoan tac: Khoi phuc gia cu cho " + rec.targetSku + ".";
            return true;
        }
        case ActionType::UPDATE_STOCK: {
            const Product* curr = productTable_.find(rec.targetSku);
            if (curr == nullptr) {
                outMessage = "Khong tim thay san pham de hoan tac ton kho.";
                return false;
            }
            int delta = rec.previousState.stock - curr->stock;
            if (!updateProductStock(rec.targetSku, delta, false)) {
                outMessage = "Khong the hoan tac ton kho cho " + rec.targetSku + ".";
                return false;
            }
            outMessage = "Da hoan tac: Khoi phuc ton kho cu cho " + rec.targetSku + ".";
            return true;
        }
        case ActionType::REMOVE_PRODUCT: {
            if (!addProduct(rec.previousState, false)) {
                outMessage = "Khong the hoan tac xoa san pham (" + rec.targetSku + ").";
                return false;
            }
            outMessage = "Da hoan tac: Khoi phuc san pham da xoa (" + rec.targetSku + ").";
            return true;
        }
    }
    return false;
}

std::vector<Product> Engine::exportAllProducts() const {
    return productTable_.getAll();
}

std::vector<Order> Engine::exportAllOrders() const {
    return orderHeap_.getAll();
}