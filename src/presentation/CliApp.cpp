#include "../../include/presentation/CliApp.hpp"
#include "../../include/persistence/CsvStorage.hpp"
#include <iostream>
#include <iomanip>
#include <limits>
#include <chrono>

namespace {


void clearInputStream() {
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}


std::string readLine(const std::string& prompt) {
    std::string input;
    std::cout << prompt;
    std::getline(std::cin, input);
    return input;
}


int readInt(const std::string& prompt) {
    int value = 0;
    while (true) {
        std::cout << prompt;
        if (std::cin >> value) {
            clearInputStream();
            return value;
        }
        std::cout << "  [!] Vui long nhap mot so nguyen hop le.\n";
        clearInputStream();
    }
}

long long readLongLong(const std::string& prompt) {
    long long value = 0;
    while (true) {
        std::cout << prompt;
        if (std::cin >> value) {
            clearInputStream();
            return value;
        }
        std::cout << "  [!] Vui long nhap mot so nguyen hop le.\n";
        clearInputStream();
    }
}


long long currentTimestampMs() {
    auto now = std::chrono::system_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()
    ).count();
}


std::string statusLabel(OrderStatus status) {
    switch (status) {
        case OrderStatus::PENDING:   return "PENDING";
        case OrderStatus::PROCESSED: return "PROCESSED";
        case OrderStatus::CANCELLED: return "CANCELLED";
    }
    return "UNKNOWN";
}

void printProductTable(const std::vector<Product>& products) {
    if (products.empty()) {
        std::cout << "  (Khong co san pham nao khop yeu cau)\n";
        return;
    }
    std::cout << std::left
              << std::setw(15) << "SKU"
              << std::setw(40) << "Ten san pham"
              << std::setw(14) << "Danh muc"
              << std::right
              << std::setw(14) << "Gia (VND)"
              << std::setw(10) << "Ton kho" << "\n";
    std::cout << std::string(93, '-') << "\n";

    for (const auto& p : products) {
        std::string shortName = p.name.size() > 37 ? p.name.substr(0, 34) + "..." : p.name;
        std::cout << std::left
                  << std::setw(15) << p.sku
                  << std::setw(40) << shortName
                  << std::setw(14) << p.category
                  << std::right
                  << std::setw(14) << p.price
                  << std::setw(10) << p.stock << "\n";
    }
    std::cout << "  -> Tong cong: " << products.size() << " san pham.\n";
}


void printOrderDetail(const Order& o) {
    std::cout << "  Ma don     : " << o.orderId << "\n"
              << "  Ma SKU     : " << o.sku << "\n"
              << "  So luong   : " << o.quantity << "\n"
              << "  Do uu tien : " << o.priority
              << " (1=Thuong, 2=Uu tien, 3=Hoa toc)\n"
              << "  Thoi gian  : " << o.createdAt << "\n"
              << "  Trang thai : " << statusLabel(o.status) << "\n";
}

} // namespace

// ham khoi tao thamm chieu 
CliApp::CliApp(Engine& engine, const std::string& productFile, const std::string& orderFile)
    : engine_(engine), productFile_(productFile), orderFile_(orderFile) {}
namespace {

// ham kiem tra san pham co dang duoc tham chieu boi don hang PENDING nao khong
bool hasPendingOrderForSku(const Engine& engine, const std::string& sku) {
    const std::vector<Order> orders = engine.exportAllOrders();
    for (const auto& o : orders) {
        if (o.sku == sku && o.status == OrderStatus::PENDING) {
            return true;
        }
    }
    return false;
}

// ham xu ly quan ly san pham (MC1)
void handleProductManagement(Engine& engine) {
    while (true) {
        std::cout << "\n--- QUAN LY SAN PHAM  ---\n"
                  << "  1. Them san pham moi\n"
                  << "  2. Cap nhat gia ban\n"
                  << "  3. Nhap / Xuat ton kho )\n"
                  << "  4. Xoa san pham theo SKU\n"
                  << "  0. Quay lai menu chinh\n";

        int sub = readInt("Chon thao tac: ");
        if (sub == 0) break;

        if (sub == 1) {
            Product p;
            p.sku = readLine("  Nhap SKU (vd GPU-RTX4070-01): ");
            p.name = readLine("  Nhap ten san pham: ");
            p.category = readLine("  Nhap danh muc (CPU/GPU/RAM/Storage/Peripheral/Game): ");
            p.price = readLongLong("  Nhap gia ban (VND > 0): ");
            p.stock = readInt("  Nhap so luong ton kho (>= 0): ");

            if (!p.isValid()) {
                std::cout << "  [!] Du lieu san pham khong hop le (SKU/Ten rong, gia <= 0 hoac ton kho < 0).\n";
                continue;
            }
            if (engine.addProduct(p)) {
                std::cout << "  [OK] Da them san pham " << p.sku << ".\n";
            } else {
                std::cout << "  [!] Them that bai (SKU co the da ton tai).\n";
            }
        } else if (sub == 2) {
            std::string sku = readLine("  Nhap SKU can doi gia: ");
            long long newPrice = readLongLong("  Nhap gia moi (VND > 0): ");
            if (newPrice <= 0) {
                std::cout << "  [!] Gia ban phai lon hon 0.\n";
                continue;
            }
            if (engine.updateProductPrice(sku, newPrice)) {
                std::cout << "  [OK] Da cap nhat gia moi cho " << sku << ".\n";
            } else {
                std::cout << "  [!] Khong tim thay SKU hoac cap nhat that bai.\n";
            }
        } else if (sub == 3) {
            std::string sku = readLine("  Nhap SKU can doi ton kho: ");
            int delta = readInt("  Nhap chenh lech ton kho (+ nhap them, - xuat bot): ");
            if (engine.updateProductStock(sku, delta)) {
                std::cout << "  [OK] Da cap nhat ton kho cho " << sku << ".\n";
            } else {
                std::cout << "  [!] Cap nhat that bai (khong tim thay SKU hoac ton kho sau khi tru < 0).\n";
            }
        } else if (sub == 4) {
            std::string sku = readLine("  Nhap SKU can xoa: ");
            if (engine.removeProduct(sku)) {
                std::cout << "  [OK] Da xoa san pham " << sku << ".\n";
            } else if (engine.getProductBySku(sku) == nullptr) {
                std::cout << "  [!] Khong tim thay SKU de xoa: " << sku << "\n";
            } else if (hasPendingOrderForSku(engine, sku)) {
                std::cout << "  [!] Khong the xoa san pham " << sku
                          << " vi dang co don hang PENDING tham chieu toi SKU nay.\n";
            } else {
                std::cout << "  [!] Xoa san pham that bai.\n";
            }
        } else {
            std::cout << "  [!] Lua chon khong hop le.\n";
        }
    }
}

// ham xuat du lieu san pham va don hang ra file CSV
void handleSaveData(const Engine& engine, const std::string& productFile, const std::string& orderFile) {
    bool okProd = CsvStorage::saveProducts(productFile, engine.exportAllProducts());
    bool okOrd = CsvStorage::saveOrders(orderFile, engine.exportAllOrders());

    std::cout << (okProd ? "  [OK] Da luu san pham ra: " : "  [!] Loi luu san pham ra: ")
              << productFile << "\n";
    std::cout << (okOrd ? "  [OK] Da luu don hang ra: " : "  [!] Loi luu don hang ra: ")
              << orderFile << "\n";
}

} // namespace

void CliApp::handleFindBySku() {
    std::cout << "\n--- TRA CUU SAN PHAM THEO SKU ---\n";
    std::string sku = readLine("  Nhap ma SKU: ");
    const Product* p = engine_.getProductBySku(sku);

    if (p == nullptr) {
        std::cout << "  [!] Khong tim thay san pham voi SKU: " << sku << "\n";
        return;
    }
    printProductTable({*p});
}

void CliApp::handleFilterByPrice() {
    std::cout << "\n--- LOC SAN PHAM THEO KHOANG GIA ---\n";
    long long minPrice = readLongLong("  Gia thap nhat (VND > 0): ");
    long long maxPrice = readLongLong("  Gia cao nhat  (VND > 0): ");

    if (minPrice <= 0 || maxPrice <= 0 || minPrice > maxPrice) {
        std::cout << "  [!] Khoang gia khong hop le (yeu cau 0 < minPrice <= maxPrice).\n";
        return;
    }

    std::vector<Product> results = engine_.filterByPriceRange(minPrice, maxPrice);
    printProductTable(results);
}

void CliApp::handleAutocomplete() {
    std::cout << "\n--- GOI Y TEN SAN PHAM THEO TIEN TO ---\n";
    std::string prefix = readLine("  Nhap tien to ten san pham: ");
    if (prefix.empty()) {
        std::cout << "  [!] Tien to khong duoc de trong.\n";
        return;
    }

    int limit = readInt("  So goi y toi da (nhap <= 0 de lay mac dinh 10): ");
    size_t maxResults = (limit > 0) ? static_cast<size_t>(limit) : 10;

    std::vector<Product> results = engine_.autocompleteByName(prefix, maxResults);
    printProductTable(results);
}

void CliApp::handleUndo() {
    std::cout << "\n--- HOAN TAC THAO TAC KHO GAN NHAT ---\n";
    std::string message;
    if (engine_.undoLastProductAction(message)) {
        std::cout << "  [OK] Da hoan tac: " << message << "\n";
    } else {
        std::cout << "  [!] "
                  << (!message.empty() ? message : "Khong co thao tac kho nao de hoan tac.")
                  << "\n";
    }
}
void CliApp::handleOrders() {
    while (true) {
        std::cout << "\n--- QUAN LY & DIEU PHOI DON HANG ---\n"
                  << "  1. Tao don hang moi\n"
                  << "  2. Xu ly don hang uu tien cao nhat\n"
                  << "  3. Tra cuu don hang theo ma\n"
                  << "  4. Huy don hang\n"
                  << "  5. Nang cap do uu tien don hang\n"
                  << "  0. Quay lai menu chinh\n";

        int sub = readInt("Chon thao tac: ");
        if (sub == 0) break;

        if (sub == 1) {
            Order o;
            o.orderId = readLine("  Nhap ma don hang (vd ORD-001): ");
            o.sku = readLine("  Nhap ma SKU dat mua: ");
            o.quantity = readInt("  Nhap so luong (> 0): ");
            o.priority = readInt("  Do uu tien (1=Thuong, 2=Uu tien, 3=Hoa toc): ");
            o.createdAt = currentTimestampMs();
            o.status = OrderStatus::PENDING;

            if (!o.isValid()) {
                std::cout << "  [!] Thong tin don hang khong hop le (kiem tra ma, so luong > 0, uu tien 1..3).\n";
                continue;
            }
            if (engine_.createOrder(o)) {
                std::cout << "  [OK] Da tao don hang " << o.orderId << ".\n";
            } else if (engine_.findOrder(o.orderId) != nullptr) {
                std::cout << "  [!] Ma don hang " << o.orderId << " da ton tai.\n";
            } else if (const Product* p = engine_.getProductBySku(o.sku); p == nullptr) {
                std::cout << "  [!] Khong tim thay san pham voi SKU: " << o.sku << "\n";
            } else if (p->stock < o.quantity) {
                std::cout << "  [!] Khong du ton kho cho SKU " << o.sku
                          << " (ton kho hien tai: " << p->stock
                          << ", yeu cau: " << o.quantity << ").\n";
            } else {
                std::cout << "  [!] Tao don hang that bai.\n";
            }
        } else if (sub == 2) {
            Order processed;
            if (engine_.processNextOrder(processed)) {
                std::cout << "  [OK] Da xu ly don hang uu tien cao nhat:\n";
                printOrderDetail(processed);
            } else {
                std::cout << "  [!] Hien khong con don hang cho xu ly.\n";
            }
        } else if (sub == 3) {
            std::string orderId = readLine("  Nhap ma don hang can tra cuu: ");
            const Order* o = engine_.findOrder(orderId);
            if (o == nullptr) {
                std::cout << "  [!] Khong tim thay don hang: " << orderId << "\n";
            } else {
                printOrderDetail(*o);
            }
        } else if (sub == 4) {
            std::string orderId = readLine("  Nhap ma don hang can huy: ");
            if (engine_.cancelOrder(orderId)) {
                std::cout << "  [OK] Da huy don hang " << orderId << ".\n";
            } else {
                const Order* existing = engine_.findOrder(orderId);
                if (existing == nullptr) {
                    std::cout << "  [!] Khong tim thay don hang: " << orderId << "\n";
                } else {
                    std::cout << "  [!] Don hang da duoc xu ly hoac da huy (trang thai hien tai: "
                              << statusLabel(existing->status) << ").\n";
                }
            }
        } else if (sub == 5) {
            std::string orderId = readLine("  Nhap ma don hang can nang uu tien: ");
            int newPriority = readInt("  Nhap do uu tien moi (1..3): ");
            if (newPriority < 1 || newPriority > 3) {
                std::cout << "  [!] Muc uu tien khong hop le (chi nhan 1..3).\n";
                continue;
            }
            if (engine_.upgradeOrderPriority(orderId, newPriority)) {
                std::cout << "  [OK] Da cap nhat uu tien cho don " << orderId << ".\n";
            } else {
                const Order* existing = engine_.findOrder(orderId);
                if (existing == nullptr) {
                    std::cout << "  [!] Khong tim thay don hang: " << orderId << "\n";
                } else {
                    std::cout << "  [!] Don hang da duoc xu ly hoac da huy (trang thai hien tai: "
                              << statusLabel(existing->status) << ").\n";
                }
            }
        } else {
            std::cout << "  [!] Lua chon khong hop le.\n";
        }
    }
}

void CliApp::printMenu() const {
    std::cout << "\n=============================================\n"
              << "  ELECTRONICS & GAME STORE - DECISION ENGINE \n"
              << "=============================================\n"
              << "  1. Tra cuu san pham theo SKU\n"
              << "  2. Quan ly san pham: Them/Sua/Xoa\n"
              << "  3. Loc san pham theo khoang gia\n"
              << "  4. Goi y ten san pham theo tien to\n"
              << "  5. Quan ly & dieu phoi don hang\n"
              << "  6. Hoan tac thao tac kho gan nhat\n"
              << "  7. Luu du lieu ra file CSV\n"
              << "  0. Thoat chuong trinh\n"
              << "=============================================\n";
}

void CliApp::run() {
    while (true) {
        printMenu();
        int choice = readInt("Nhap lua chon cua ban: ");

        switch (choice) {
            case 1: handleFindBySku(); break;
            case 2: handleProductManagement(engine_); break;
            case 3: handleFilterByPrice(); break;
            case 4: handleAutocomplete(); break;
            case 5: handleOrders(); break;
            case 6: handleUndo(); break;
            case 7: handleSaveData(engine_, productFile_, orderFile_); break;
            case 0: {
                std::string ans = readLine("Ban co muon luu du lieu ra CSV truoc khi thoat? (y/n): ");
                if (!ans.empty() && (ans[0] == 'y' || ans[0] == 'Y')) {
                    handleSaveData(engine_, productFile_, orderFile_);
                }
                std::cout << "Tam biet!\n";
                return;
            }
            default:
                std::cout << "  [!] Lua chon khong hop le, vui long chon tu 0 den 7.\n";
                break;
        }
    }
}
