#include "core/Trie.hpp"
#include <algorithm>
#include <cctype>
#include <cstddef>
Trie::TrieNode::TrieNode() {
    for (int i = 0; i < ALPHABET_SIZE; i++) {
        children[i] = nullptr;
    }
}
Trie::Trie() {
    root_ = new TrieNode();
}
Trie::~Trie() {
    destroy(root_);
    root_ = nullptr;
}
void Trie::insert(const std::string& name, const std::string& sku) {
    std::string key = normalize(name);
    if (key.empty() || sku.empty()) return;
    TrieNode* cur = root_;
    std::vector<TrieNode*> path;
    path.reserve(key.size() + 1);
    path.push_back(cur);
    for (size_t i = 0; i < key.size(); i++) {
        int idx = (unsigned char)key[i];
        if (cur->children[idx] == nullptr) {
            cur->children[idx] = new TrieNode();
        }
        cur = cur->children[idx];
        path.push_back(cur);
    }
    size_t l = 0, r = cur->skus.size();
    while (l < r) {
        size_t mid = l + (r - l) / 2;
        if (cur->skus[mid] < sku) l = mid + 1;
        else r = mid;
    }
    if (l < cur->skus.size() && cur->skus[l] == sku) {
        return;
    }
    cur->skus.insert(cur->skus.begin() + (ptrdiff_t)l, sku);
    for (size_t i = 0; i < path.size(); i++) {
        path[i]->passCount++;
    }
}
bool Trie::remove(const std::string& name, const std::string& sku) {
    std::string key = normalize(name);
    if (key.empty() || sku.empty()) return false;
    TrieNode* cur = root_;
    std::vector<TrieNode*> path;
    path.reserve(key.size() + 1);
    path.push_back(cur);
    for (size_t i = 0; i < key.size(); i++) {
        int idx = (unsigned char)key[i];
        if (cur->children[idx] == nullptr) {
            return false;
        }
        cur = cur->children[idx];
        path.push_back(cur);
    }
    size_t l = 0, r = cur->skus.size();
    while (l < r) {
        size_t mid = l + (r - l) / 2;
        if (cur->skus[mid] < sku) l = mid + 1;
        else r = mid;
    }
    if (l == cur->skus.size() || cur->skus[l] != sku) {
        return false;
    }
    cur->skus.erase(cur->skus.begin() + (ptrdiff_t)l);
    for (size_t i = 0; i < path.size(); i++) {
        path[i]->passCount--;
    }
    for (size_t i = key.size(); i > 0; i--) {
        TrieNode* node = path[i];
        if (node->passCount == 0) {
            int idx = (unsigned char)key[i - 1];
            path[i - 1]->children[idx] = nullptr;
            delete node;
        } else {
            break;
        }
    }
    return true;
}
std::vector<std::string> Trie::searchPrefix(const std::string& prefix, size_t limit) const {
    std::vector<std::string> res;
    if (limit == 0 || prefix.empty()) return res;
    std::string key = normalize(prefix);
    if (key.empty()) return res;
    const TrieNode* cur = root_;
    for (size_t i = 0; i < key.size(); i++) {
        int idx = (unsigned char)key[i];
        if (cur->children[idx] == nullptr) {
            return res;
        }
        cur = cur->children[idx];
    }
    if (cur->passCount <= 0) return res;
    res.reserve(std::min<size_t>(limit, (size_t)cur->passCount));
    collectSkus(cur, res, limit);
    return res;
}
void Trie::destroy(TrieNode* node) {
    if (node == nullptr) return;
    for (int i = 0; i < TrieNode::ALPHABET_SIZE; i++) {
        if (node->children[i] != nullptr) {
            destroy(node->children[i]);
        }
    }
    delete node;
}
void Trie::collectSkus(const TrieNode* node, std::vector<std::string>& out, size_t limit) const {
    if (node == nullptr || out.size() >= limit) return;
    for (size_t i = 0; i < node->skus.size(); i++) {
        out.push_back(node->skus[i]);
        if (out.size() >= limit) return;
    }
    for (int i = 32; i <= 64; i++) {
        if (node->children[i] != nullptr) {
            collectSkus(node->children[i], out, limit);
            if (out.size() >= limit) return;
        }
    }
    for (int i = 91; i <= 126; i++) {
        if (node->children[i] != nullptr) {
            collectSkus(node->children[i], out, limit);
            if (out.size() >= limit) return;
        }
    }
}
std::string Trie::normalize(const std::string& s) {
    std::string res;
    res.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char ch = (unsigned char)s[i];
        if (ch >= 32 && ch < 127) {
            res += (char)std::tolower(ch);
        }
    }
    return res;
}
