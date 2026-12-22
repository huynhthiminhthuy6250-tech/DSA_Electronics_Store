#include <cassert>
#include <iostream>
#include <string>
#include "../include/core/UndoStack.hpp"

using namespace std;

int main() {
    UndoRecord out;

    UndoStack defaultStack;
    assert(defaultStack.empty());
    assert(defaultStack.size() == 0);
    assert(!defaultStack.pop(out));

    for (int i = 0; i < 60; ++i) {
        Product p;
        p.sku = "DEF_" + to_string(i);
        defaultStack.push({ActionType::ADD_PRODUCT, p, p.sku});
    }
    assert(defaultStack.size() == 50); 

    UndoStack stack(50);
    for (int i = 0; i < 55; ++i) {
        Product p;
        p.sku = "SKU_" + to_string(i);
        stack.push({ActionType::ADD_PRODUCT, p, p.sku});
    }
    assert(stack.size() == 50);

    for (int i = 54; i >= 5; --i) {
        assert(stack.pop(out));
        assert(out.targetSku == "SKU_" + to_string(i));
    }
    assert(stack.empty());
    assert(!stack.pop(out));

    stack.push({ActionType::ADD_PRODUCT, Product{}, "SP_1"});
    stack.push({ActionType::UPDATE_PRICE, Product{}, "SP_2"});
    stack.push({ActionType::UPDATE_STOCK, Product{}, "SP_3"});
    stack.push({ActionType::REMOVE_PRODUCT, Product{}, "SP_4"});
    assert(stack.size() == 4);

    assert(stack.pop(out) && out.type == ActionType::REMOVE_PRODUCT && out.targetSku == "SP_4");
    assert(stack.pop(out) && out.type == ActionType::UPDATE_STOCK && out.targetSku == "SP_3");
    assert(stack.pop(out) && out.type == ActionType::UPDATE_PRICE && out.targetSku == "SP_2");
    assert(stack.pop(out) && out.type == ActionType::ADD_PRODUCT && out.targetSku == "SP_1");
    assert(stack.empty());

    UndoStack smallStack(3);
    smallStack.push({ActionType::ADD_PRODUCT, Product{}, "A"});
    smallStack.push({ActionType::ADD_PRODUCT, Product{}, "B"});
    smallStack.push({ActionType::ADD_PRODUCT, Product{}, "C"});
    smallStack.push({ActionType::ADD_PRODUCT, Product{}, "D"}); 
    assert(smallStack.pop(out) && out.targetSku == "D");
    smallStack.push({ActionType::ADD_PRODUCT, Product{}, "E"}); 
    assert(smallStack.pop(out) && out.targetSku == "E");
    assert(smallStack.pop(out) && out.targetSku == "C");
    assert(smallStack.pop(out) && out.targetSku == "B");
    assert(smallStack.empty());

    Product pendingProd;
    pendingProd.sku = "SKU_PENDING";
    stack.push({ActionType::ADD_PRODUCT, pendingProd, pendingProd.sku});
    assert(stack.pop(out));
    bool hasPendingOrder = true;
    if (hasPendingOrder) {
        stack.push(out); 
    }
    assert(stack.size() == 1);

    stack.clear();
    assert(stack.empty());
    assert(stack.size() == 0);
    assert(!stack.pop(out));

    stack.push({ActionType::UPDATE_PRICE, Product{}, "AFTER_CLEAR"});
    assert(stack.size() == 1);
    assert(stack.pop(out) && out.targetSku == "AFTER_CLEAR");
    assert(stack.empty());

    cout << "tat ca testcase UndoStack da dat" << endl;
    return 0;
}
