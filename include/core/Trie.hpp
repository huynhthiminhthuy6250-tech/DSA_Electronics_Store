#pragma once
#include <string>
#include <vector>

/**
 * R3: Trie tự cài đặt cho tìm kiếm tiền tố tên sản phẩm (không phân biệt hoa/thường)
 * Người phụ trách: Trần Nhật An (25133002)
 */
class Trie {
public:
    Trie();
    ~Trie();

    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;

    // Thêm (name, sku) vào Trie
    void insert(const std::string& name, const std::string& sku);

    // Xóa (name, sku) khỏi Trie khi sản phẩm bị xóa
    bool remove(const std::string& name, const std::string& sku);

    // Gợi ý tối đa `limit` mã sku có tên bắt đầu bằng `prefix`
    std::vector<std::string> searchPrefix(const std::string& prefix, size_t limit = 10) const;

private:
    struct TrieNode {
        static constexpr int ALPHABET_SIZE = 128; // ASCII chuẩn
        TrieNode* children[ALPHABET_SIZE];
        std::vector<std::string> skus; // Các sku kết thúc tại nút này
        int passCount = 0;             // Số lượng từ đi qua nút này (hỗ trợ xóa an toàn)

        TrieNode();
    };

    TrieNode* root_;

    void destroy(TrieNode* node);
    void collectSkus(const TrieNode* node, std::vector<std::string>& out, size_t limit) const;
    static std::string normalize(const std::string& s);
};
