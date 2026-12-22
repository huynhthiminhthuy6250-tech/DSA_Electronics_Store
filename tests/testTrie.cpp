#include <cassert>
#include <chrono>
#include <iostream>
#include <string>
#include <vector>
#include "Trie.hpp"
std::string padNum(int val, int width) {
    std::string s = std::to_string(val);
    while ((int)s.size() < width) s = "0" + s;
    return s;
}
std::string makeSku(int id) {
    return "SKU" + padNum(id, 6);
}
std::string makeTieSku(int id) {
    return "T" + padNum(id, 2);
}
std::string toggleCase(const std::string& s, int mode) {
    std::string r = s;
    for (size_t i = 0; i < r.size(); i++) {
        unsigned char ch = (unsigned char)r[i];
        if (mode == 1 && ch >= 'A' && ch <= 'Z') r[i] = (char)(ch + 32);
        else if (mode == 2 && ch >= 'a' && ch <= 'z') r[i] = (char)(ch - 32);
    }
    return r;
}
long long elapsedMs(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(b - a).count();
}
void testEmptyTrie() {
    Trie t;
    assert(t.searchPrefix("").empty());
    assert(t.searchPrefix("", 5).empty());
    assert(t.searchPrefix("", 0).empty());
    assert(t.searchPrefix("ram").empty());
    assert(t.searchPrefix("ram", 0).empty());
    assert(t.searchPrefix("ram", 100).empty());
    assert(!t.remove("RAM", "S1"));
    assert(!t.remove("", "S1"));
    assert(!t.remove("RAM", ""));
    std::cout << "[PASS] testEmptyTrie\n";
}

void testCaseDupAndTieBreak() {
    Trie t;
    std::string tm;
    tm += (char)0xE2;
    tm += (char)0x84;
    tm += (char)0xA2;
    t.insert("RAM", "S3");
    t.insert("RAM 16GB", "S2");
    t.insert("RAM 16GB", "S10");
    t.insert("RAM 16GB", "S1");
    t.insert("ram 16gb", "S1");
    t.insert("RAM" + tm + " 16GB", "S1");
    t.insert("RAM1", "R1");
    t.insert("RAM 8GB", "S4");
    t.insert("RAM Corsair 16GB", "S5");
    t.insert("RAM Corsair 16GB", "S5");
    assert((t.searchPrefix("ram 16gb") == std::vector<std::string>{"S1", "S10", "S2"}));
    assert((t.searchPrefix("ram") == std::vector<std::string>{"S3", "S1", "S10", "S2", "S4", "S5", "R1"}));
    assert((t.searchPrefix("RAM COR") == std::vector<std::string>{"S5"}));
    t.insert("CPU i5", "SAME1");
    t.insert("GPU RTX", "SAME1");
    assert((t.searchPrefix("cpu") == std::vector<std::string>{"SAME1"}));
    assert((t.searchPrefix("gpu") == std::vector<std::string>{"SAME1"}));
    assert(t.remove("CPU i5", "SAME1"));
    assert(t.searchPrefix("cpu").empty());
    assert((t.searchPrefix("gpu") == std::vector<std::string>{"SAME1"}));
    std::cout << "[PASS] testCaseDupAndTieBreak\n";
}
void testAsciiAndFilter() {
    Trie t;
    std::string tm;
    tm += (char)0xE2;
    tm += (char)0x84;
    tm += (char)0xA2;
    std::string vn;
    vn += (char)0xC4;
    vn += (char)0x90;
    vn += (char)0xC3;
    vn += (char)0xA8;
    std::string ctrl;
    ctrl += (char)127;
    ctrl += (char)1;
    ctrl += (char)31;
    t.insert("", "E1");
    t.insert("NoSku", "");
    t.insert("", "");
    t.insert(std::string("\t\n\r") + ctrl, "CTRL");
    t.insert(tm + vn, "UNI");
    assert(t.searchPrefix("\t").empty());
    assert(t.searchPrefix(ctrl).empty());
    assert(t.searchPrefix(tm).empty());
    assert(t.searchPrefix(vn).empty());
    t.insert("X~", "A7");
    t.insert("Xa", "A6");
    t.insert("X_", "A5");
    t.insert("X[", "A4");
    t.insert("X@", "A3");
    t.insert("X0", "A2");
    t.insert("X ", "A1");
    t.insert("XZ", "A8");
    assert((t.searchPrefix("x", 20) == std::vector<std::string>{"A1", "A2", "A3", "A4", "A5", "A6", "A8", "A7"}));
    t.insert("A\tB\nC" + ctrl + "D" + tm + "E", "W1");
    assert((t.searchPrefix("abcd") == std::vector<std::string>{"W1"}));
    assert(t.remove("ABCDE", "W1"));
    assert(t.searchPrefix("abcde").empty());
    t.insert("RAM" + vn + " LED", "V1");
    assert((t.searchPrefix("ram l") == std::vector<std::string>{"V1"}));
    assert(t.remove("ram led", "V1"));
    assert(t.searchPrefix("ram l").empty());
    t.insert("  Lead", "L1");
    assert((t.searchPrefix(" ") == std::vector<std::string>{"L1"}));
    assert((t.searchPrefix("  lead") == std::vector<std::string>{"L1"}));
    assert(t.searchPrefix("lead").empty());
    assert(t.remove("  LEAD", "L1"));
    assert(t.searchPrefix(" ").empty());
    t.insert("CPU Intel i5-12400F/v2 (Box) +1.5#", "P1");
    assert((t.searchPrefix("cpu intel i5-12400f/v2 (b") == std::vector<std::string>{"P1"}));
    std::cout << "[PASS] testAsciiAndFilter\n";
}
void testRemoveAndReinsert() {
    Trie t;
    std::string tm;
    tm += (char)0xE2;
    tm += (char)0x84;
    tm += (char)0xA2;
    t.insert("P", "1");
    t.insert("P", "2");
    t.insert("P A", "3");
    t.insert("P A B", "4");
    t.insert("P C", "5");
    assert(!t.remove("P", "999"));
    assert(!t.remove("P Z", "1"));
    assert(!t.remove("Q", "1"));
    assert(!t.remove("", "1"));
    assert(!t.remove("P", ""));
    assert(!t.remove(tm, "1"));
    assert((t.searchPrefix("p") == std::vector<std::string>{"1", "2", "3", "4", "5"}));
    assert(t.remove("P", "1"));
    assert(!t.remove("P", "1"));
    assert((t.searchPrefix("p") == std::vector<std::string>{"2", "3", "4", "5"}));
    assert(t.remove("p", "2"));
    assert((t.searchPrefix("p") == std::vector<std::string>{"3", "4", "5"}));
    assert(t.remove("P A B", "4"));
    assert(t.searchPrefix("p a b").empty());
    assert((t.searchPrefix("p a") == std::vector<std::string>{"3"}));
    assert(t.remove("p a", "3"));
    assert(t.searchPrefix("p a").empty());
    assert((t.searchPrefix("p") == std::vector<std::string>{"5"}));
    assert(t.remove("P C", "5"));
    assert(t.searchPrefix("p").empty());
    t.insert("P A B", "9");
    assert((t.searchPrefix("p") == std::vector<std::string>{"9"}));
    assert(t.remove("p a b", "9"));
    assert(t.searchPrefix("p").empty());
    t.insert("Monitor", "M1");
    assert(!t.remove("Mon", "M1"));
    assert((t.searchPrefix("mon") == std::vector<std::string>{"M1"}));
    assert(t.remove("MONITOR", "M1"));
    assert(t.searchPrefix("mon").empty());
    std::cout << "[PASS] testRemoveAndReinsert\n";
}
void testLongAndHeavyDup() {
    Trie t;
    std::string longName(500, 'A');
    t.insert(longName, "L1");
    assert((t.searchPrefix(longName.substr(0, 250)) == std::vector<std::string>{"L1"}));
    assert(t.searchPrefix(longName + "a").empty());
    assert(t.remove(longName, "L1"));
    assert(t.searchPrefix(longName.substr(0, 10)).empty());
    for (int i = 299; i >= 0; i--) {
        t.insert("Fan 120mm", "K" + padNum(i, 3));
    }
    assert(t.searchPrefix("fan 120mm").size() == 10);
    assert(t.searchPrefix("fan 120mm", 300).size() == 300);
    for (int i = 0; i < 300; i += 2) {
        assert(t.remove("FAN 120MM", "K" + padNum(i, 3)));
    }
    std::vector<std::string> remOdd = t.searchPrefix("fan 120mm", 300);
    assert(remOdd.size() == 150);
    for (int i = 0; i < 150; i++) assert(remOdd[i] == "K" + padNum(i * 2 + 1, 3));
    t.insert("FAN 120MM", "K001");
    assert(t.searchPrefix("fan 120mm", 300).size() == 150);
    for (int i = 1; i < 300; i += 2) {
        assert(t.remove("fan 120mm", "K" + padNum(i, 3)));
    }
    assert(t.searchPrefix("fan 120mm").empty());
    std::cout << "[PASS] testLongAndHeavyDup\n";
}
void testStress100k() {
    const int total = 100000;
    const std::vector<std::string> cats = {"RAM", "CPU", "SSD", "GPU", "PSU"};
    const std::vector<std::string> brands = {"Corsair", "Kingston", "Intel", "AMD", "Samsung", "ASUS", "MSI", "Gigabyte", "WD", "Crucial"};
    const std::vector<std::string> specs = {"8GB", "16GB", "32GB", "64GB", "128GB", "256GB", "512GB", "1TB", "2TB", "4TB"};
    std::vector<std::string> names;
    std::vector<std::string> skus;
    names.reserve(total);
    skus.reserve(total);
    for (int i = 0; i < total; i++) {
        int c = i % 5;
        int b = (i / 5) % 10;
        int s = (i / 50) % 10;
        int m = i / 500;
        std::string name = cats[c] + " " + brands[b] + " " + specs[s] + " M" + std::to_string(100 + m);
        names.push_back(toggleCase(name, i % 3));
        skus.push_back(makeSku(i));
    }
    Trie t;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < total; i++) t.insert(names[i], skus[i]);
    auto t1 = std::chrono::steady_clock::now();
    std::cout << "Insert " << total << ": " << elapsedMs(t0, t1) << " ms\n";
    assert(t.searchPrefix("").empty());
    assert(t.searchPrefix("", 5).empty());
    assert(t.searchPrefix("ram", 0).empty());
    assert(t.searchPrefix("khongtontai").empty());
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 10000; i++) {
        int idx = i * 10;
        t.insert(names[idx], skus[idx]);
        t.insert(toggleCase(names[idx], (idx + 1) % 3), skus[idx]);
    }
    t1 = std::chrono::steady_clock::now();
    std::cout << "Duplicate insert 20000: " << elapsedMs(t0, t1) << " ms\n";
    for (int i = 49; i >= 0; i--) t.insert(toggleCase("RAM TestTie 16GB", i % 3), makeTieSku(i));
    std::vector<std::string> tieRes = t.searchPrefix("ram testtie 16gb");
    assert(tieRes.size() == 10);
    for (int i = 0; i < 10; i++) assert(tieRes[i] == makeTieSku(i));
    assert(t.searchPrefix("ram testtie 16gb", 100).size() == 50);
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 10000; i++) {
        int idx = i * 10;
        std::vector<std::string> r = t.searchPrefix(names[idx], 5);
        assert(r.size() == 1 && r[0] == skus[idx]);
    }
    t1 = std::chrono::steady_clock::now();
    std::cout << "Search exact 10000: " << elapsedMs(t0, t1) << " ms\n";
    std::vector<std::string> p1 = t.searchPrefix("ram corsair 8gb");
    assert(p1.size() == 10);
    for (int m = 0; m < 10; m++) assert(p1[m] == skus[m * 500]);
    assert(t.searchPrefix("RAM CORSAIR 8GB", 250).size() == 200);
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20000; i++) assert(t.remove(names[i], skus[i]));
    t1 = std::chrono::steady_clock::now();
    std::cout << "Remove 20000: " << elapsedMs(t0, t1) << " ms\n";
    for (int i = 0; i < 20000; i += 20) {
        assert(!t.remove(names[i], skus[i]));
        assert(t.searchPrefix(names[i]).empty());
    }
    std::vector<std::string> p2 = t.searchPrefix("ram corsair 8gb");
    assert(p2.size() == 10);
    for (int m = 0; m < 10; m++) assert(p2[m] == skus[(40 + m) * 500]);
    assert(t.searchPrefix("ram corsair 8gb", 250).size() == 160);
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20000; i++) {
        t.insert(names[i], skus[i]);
        std::vector<std::string> r = t.searchPrefix(names[i], 5);
        assert(r.size() == 1 && r[0] == skus[i]);
        if (i % 100 == 0) assert(t.searchPrefix("ram").size() == 10);
        if (i % 2 == 0) {
            assert(t.remove(names[i], skus[i]));
            assert(t.searchPrefix(names[i]).empty());
        } else {
            assert(t.searchPrefix(names[i]).size() == 1);
        }
    }
    t1 = std::chrono::steady_clock::now();
    std::cout << "Mixed loop 20000: " << elapsedMs(t0, t1) << " ms\n";
    for (int i = 0; i < 50; i += 2) assert(t.remove("ram testtie 16gb", makeTieSku(i)));
    std::vector<std::string> tieOdd = t.searchPrefix("RAM TESTTIE 16GB", 50);
    assert(tieOdd.size() == 25);
    for (int i = 0; i < 25; i++) assert(tieOdd[i] == makeTieSku(i * 2 + 1));
    for (int i = 1; i < 50; i += 2) assert(t.remove("RAM TESTTIE 16GB", makeTieSku(i)));
    assert(t.searchPrefix("ram testtie").empty());
    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < total; i++) {
        bool expected = (i >= 20000) || (i % 2 == 1);
        assert(t.remove(names[i], skus[i]) == expected);
    }
    t1 = std::chrono::steady_clock::now();
    std::cout << "Clear remaining: " << elapsedMs(t0, t1) << " ms\n";
    for (size_t i = 0; i < cats.size(); i++) assert(t.searchPrefix(cats[i]).empty());
    assert(t.searchPrefix("").empty());
    t.insert("PostClear", "PC1");
    assert((t.searchPrefix("post") == std::vector<std::string>{"PC1"}));
    assert(t.remove("postclear", "PC1"));
    assert(t.searchPrefix("post").empty());
    std::cout << "[PASS] testStress100k\n";
}
int main() {
    testEmptyTrie();

    testCaseDupAndTieBreak();
    testAsciiAndFilter();
    testRemoveAndReinsert();
    testLongAndHeavyDup();
    testStress100k();
    std::cout << "ALL UNIT & STRESS TESTS PASSED\n";
    return 0;
}
