#include "core/HashTable.hpp"
#include <cassert>
#include <iostream>

int main() {
    HashTable ht(4); // Cố tình chọn nhỏ để test rehash

    Product p1{"GPU-4070", "RTX 4070 Super", "GPU", 16500000, 10};
    Product p2{"CPU-7800", "Ryzen 7 7800X3D", "CPU", 9800000, 5};

    assert(ht.insert(p1) == true);
    assert(ht.insert(p1) == false); // Trùng SKU phải báo false
    assert(ht.insert(p2) == true);

    assert(ht.find("GPU-4070") != nullptr);
    assert(ht.find("KHONG-CO") == nullptr);

    assert(ht.updateStock("GPU-4070", -3) == true);
    assert(ht.find("GPU-4070")->stock == 7);
    assert(ht.updateStock("GPU-4070", -20) == false); // Âm tồn kho -> từ chối

    // Test thêm 50 sản phẩm để kích hoạt rehash
    for (int i = 0; i < 50; ++i) {
        Product p{"SKU-" + std::to_string(i), "Item " + std::to_string(i), "RAM", 1000000, 5};
        assert(ht.insert(p) == true);
    }
    assert(ht.size() == 52);
    assert(ht.remove("SKU-10") == true);
    assert(ht.find("SKU-10") == nullptr);

    std::cout << "Tat ca unit test HashTable da PASS! (Load factor: " << ht.loadFactor() << ")\n";
    return 0;
}