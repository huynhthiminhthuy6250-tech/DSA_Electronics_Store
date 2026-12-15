#pragma once
#include <string>

struct Product {
    std::string sku;       // Khóa chính duy nhất, vd: "GPU-RTX4070-01"
    std::string name;      // Tên sản phẩm, tối đa 120 ký tự
    std::string category;  // CPU, GPU, RAM, Storage, Peripheral, Game
    long long price = 0;   // Giá bán (VNĐ), > 0
    int stock = 0;         // Tồn kho, >= 0

    bool isValid() const {
        return !sku.empty() && !name.empty() && price > 0 && stock >= 0;
    }
};
