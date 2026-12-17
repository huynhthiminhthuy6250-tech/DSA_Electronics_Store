#include "persistence/CsvStorage.hpp"
#include <iostream>
#include <fstream>
#include <cassert>
#include <chrono>

int main() {
    std::cout << "=== BAT DAU KIEM TRA TANG PERSISTENCE ===\n";

    // TEST 1: File khong ton tai (khong duoc crash, phai tra ve false)
    std::vector<Product> emptyProds;
    assert(CsvStorage::loadProducts("khong_ton_tai.csv", emptyProds) == false);
    assert(emptyProds.empty());
    std::cout << "[PASS] Test 1: Xu ly an toan khi file khong ton tai.\n";

    // TEST 2: Ca bien chuoi dac biet (dau phay, ngoac kep) & ky tu \r\n cua Windows
    std::vector<Product> edgeProds = {
        {"SKU-EDGE-01", "Combo Phim, Chuot \"Pro\" Gaming", "Peripheral", 1250000, 15},
        {"SKU-EDGE-02", "Card do hoa RTX 4070, ban OC", "GPU", 16500000, 0} // stock = 0 van hop le
    };
    assert(CsvStorage::saveProducts("temp_edge_products.csv", edgeProds) == true);

    std::vector<Product> loadedEdge;
    // Nap thu 2 lan lien tiep de kiem tra outProducts.clear() co hoat dong khong
    assert(CsvStorage::loadProducts("temp_edge_products.csv", loadedEdge) == true);
    assert(CsvStorage::loadProducts("temp_edge_products.csv", loadedEdge) == true);
    assert(loadedEdge.size() == 2);
    assert(loadedEdge[0].name == "Combo Phim, Chuot \"Pro\" Gaming");
    assert(loadedEdge[1].stock == 0);
    std::cout << "[PASS] Test 2: Giu nguyen dau phay/ngoac kep va xoa du lieu cu khi nap lai.\n";

    // TEST 3: Du lieu rac / sai dinh dang + xuong dong Windows (\r\n)
    {
        std::ofstream dirty("temp_dirty_orders.csv", std::ios::binary);
        dirty << "orderId,sku,quantity,priority,createdAt,status\r\n";
        dirty << "ORD-001,SKU-EDGE-01,2,3,1765800000123,PENDING\r\n";      // Hop le
        dirty << "ORD-002,SKU-EDGE-02,1,2,1765800000456,PROCESSED\r\n";    // Hop le
        dirty << "ORD-003,SKU-EDGE-01,5,1,1765800000789,CANCELLED\r\n";    // Hop le
        dirty << "ORD-BAD-1,SKU-EDGE-01,-5,1,1765800000999,PENDING\r\n";   // Loi: quantity am
        dirty << "ORD-BAD-2,SKU-EDGE-01,2,9,1765800000999,PENDING\r\n";    // Loi: priority = 9
        dirty << "ORD-BAD-3,SKU-EDGE-01,abc,1,1765800000999,PENDING\r\n";  // Loi: chu trong cot so
        dirty << "ORD-BAD-4,SKU-EDGE-01,2,1,1765800000999,SHIPPING\r\n";   // Loi: trang thai la
    }
    std::vector<Order> loadedOrders;
    assert(CsvStorage::loadOrders("temp_dirty_orders.csv", loadedOrders) == true);
    assert(loadedOrders.size() == 3); // Chi 3 dong dau hop le duoc giu lai
    assert(loadedOrders[0].status == OrderStatus::PENDING);
    assert(loadedOrders[1].status == OrderStatus::PROCESSED);
    assert(loadedOrders[2].status == OrderStatus::CANCELLED);

    // Luu nguoc lai va doc lan nua de kiem tra saveOrders
    assert(CsvStorage::saveOrders("temp_clean_orders.csv", loadedOrders) == true);
    std::vector<Order> reloadedOrders;
    assert(CsvStorage::loadOrders("temp_clean_orders.csv", reloadedOrders) == true);
    assert(reloadedOrders.size() == 3);
    assert(reloadedOrders[2].orderId == "ORD-003");
    std::cout << "[PASS] Test 3: Loc dung du lieu rac, chiu duoc \\r\\n va doc/ghi du 3 trang thai Order.\n";

    // TEST 4: Kiem tra quy mo lon 100.000 ban ghi (Moc 2 cua do an)
    auto start = std::chrono::high_resolution_clock::now();
    std::vector<Product> mock100k = CsvStorage::generateMockProducts(100000);
    assert(mock100k.size() == 100000);
    assert(CsvStorage::saveProducts("temp_100k.csv", mock100k) == true);

    std::vector<Product> loaded100k;
    assert(CsvStorage::loadProducts("temp_100k.csv", loaded100k) == true);
    auto end = std::chrono::high_resolution_clock::now();

    assert(loaded100k.size() == 100000);
    assert(loaded100k[0].sku == mock100k[0].sku);
    assert(loaded100k[99999].price == mock100k[99999].price);

    double ms = std::chrono::duration<double, std::milli>(end - start).count();
    std::cout << "[PASS] Test 4: Sinh + Ghi + Doc 100.000 san pham trong " << ms << " ms.\n";

    std::cout << "=== TAT CA 4 BAI TEST DEU THANH CONG! ===\n";
    return 0;
}