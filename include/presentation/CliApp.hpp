#pragma once
#include "../core/Engine.hpp"
#include <string>

/**
 * Tầng Presentation: Giao diện dòng lệnh (CLI) nhận input và hiển thị output.
 * Tuyệt đối KHÔNG chứa logic cấu trúc dữ liệu.
 * Người phụ trách: Hà Minh Đức (25110186)
 */
class CliApp {
public:
    CliApp(Engine& engine, const std::string& productFile, const std::string& orderFile);
    void run();

private:
    Engine& engine_;
    std::string productFile_;
    std::string orderFile_;

    void printMenu() const;
    void handleFindBySku();
    void handleFilterByPrice();
    void handleAutocomplete();
    void handleOrders();
    void handleUndo();
};
