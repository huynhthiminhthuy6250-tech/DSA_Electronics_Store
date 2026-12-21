#include "../include/core/PriceIndex.hpp"
#include <cassert>
#include <iostream>
#include <vector>

static void testOrderAndTieBreak() {
    PriceIndex index;
    std::vector<Product> products{
        {"GPU-RTX4070-02", "RTX 4070 B", "GPU", 15000000LL, 4},
        {"CPU-I5-13600K",  "i5 13600K",  "CPU", 7500000LL,  8},
        {"GPU-RTX4070-01", "RTX 4070 A", "GPU", 15000000LL, 2},
        {"RAM-DDR5-16G",   "DDR5 16GB",  "RAM", 1500000LL,  15}
    };

    index.bulkLoad(products);
    assert(index.size() == 4);

    auto list = index.rangeQuery(1000000LL, 20000000LL);
    assert(list.size() == 4);
    assert(list[0] == "RAM-DDR5-16G");
    assert(list[1] == "CPU-I5-13600K");
    assert(list[2] == "GPU-RTX4070-01");
    assert(list[3] == "GPU-RTX4070-02");

    std::cout << "[PASS] testOrderAndTieBreak\n";
}

static void testBoundaryAndInvalidInputs() {
    PriceIndex index;
    index.bulkLoad({
        {"P-01", "Item 1", "GPU", 5000000LL, 1},
        {"P-02", "Item 2", "GPU", 5000000LL, 2},
        {"P-03", "Item 3", "CPU", 9000000LL, 3}
    });

    // minPrice == maxPrice
    auto exact = index.rangeQuery(5000000LL, 5000000LL);
    assert(exact.size() == 2);
    assert(exact[0] == "P-01" && exact[1] == "P-02");

    // Khoảng không có sản phẩm
    assert(index.rangeQuery(6000000LL, 8000000LL).empty());

    // minPrice > maxPrice
    assert(index.rangeQuery(10000000LL, 5000000LL).empty());

    // Giá <= 0
    assert(index.rangeQuery(0LL, 5000000LL).empty());
    assert(index.rangeQuery(-100LL, 5000000LL).empty());

    std::cout << "[PASS] testBoundaryAndInvalidInputs\n";
}

static void testSyncUpdateRemoveAndUndo() {
    PriceIndex index;
    index.insert("SKU-A", 10000000LL);
    index.insert("SKU-B", 6000000LL);
    assert(index.size() == 2);

    // Cập nhật giá SKU-A từ 10tr xuống 5tr -> lọc lại phải ra thứ tự mới
    assert(index.updatePrice("SKU-A", 10000000LL, 5000000LL));
    auto q1 = index.rangeQuery(1000000LL, 12000000LL);
    assert(q1.size() == 2);
    assert(q1[0] == "SKU-A" && q1[1] == "SKU-B");

    // Mô phỏng hoàn tác đổi giá: đưa SKU-A từ 5tr về lại 10tr
    assert(index.updatePrice("SKU-A", 5000000LL, 10000000LL));
    auto q2 = index.rangeQuery(1000000LL, 12000000LL);
    assert(q2.size() == 2);
    assert(q2[0] == "SKU-B" && q2[1] == "SKU-A");

    // Xóa SKU-B - lọc lại không còn xuất hiện
    assert(index.remove("SKU-B", 6000000LL));
    assert(index.size() == 1);
    auto q3 = index.rangeQuery(1000000LL, 12000000LL);
    assert(q3.size() == 1 && q3[0] == "SKU-A");

    std::cout << "[PASS] testSyncUpdateRemoveAndUndo\n";
}

int main() {
    testOrderAndTieBreak();
    testBoundaryAndInvalidInputs();
    testSyncUpdateRemoveAndUndo();
    std::cout << "ALL PRICE INDEX TESTS PASSED!\n";
    return 0;
}
