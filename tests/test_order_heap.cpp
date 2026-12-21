#include "../include/core/OrderHeap.hpp"
#include "../include/core/UndoStack.hpp"
#include <cassert>
#include <iostream>
#include <string>

using namespace std;
void testOrderHeap() {
    OrderHeap heap;
    Order out;

    assert(heap.empty());
    assert(heap.size() == 0);
    assert(heap.peekMax() == nullptr);
    assert(!heap.popMax(out));
    assert(heap.findById("ORD999") == nullptr);
    assert(!heap.cancelOrder("ORD999"));

    Order o1{ "ORD002", "RAM16", 1, 2, 100, OrderStatus::PENDING };
    Order o2{ "ORD001", "CPU01", 1, 3, 200, OrderStatus::PENDING };
    Order o3{ "ORD003", "VGA01", 1, 3, 150, OrderStatus::PENDING }; 
    Order o4{ "ORD000", "SSD01", 1, 3, 150, OrderStatus::PENDING }; 

    assert(heap.push(o1));
    assert(heap.push(o2));
    assert(heap.push(o3));
    assert(heap.push(o4));
    assert(!heap.push(o1)); 
    assert(heap.popMax(out) && out.orderId == "ORD000");
    assert(out.status == OrderStatus::PROCESSED); 
    assert(heap.popMax(out) && out.orderId == "ORD003");
    assert(heap.popMax(out) && out.orderId == "ORD001");
    assert(heap.popMax(out) && out.orderId == "ORD002");
    assert(heap.empty());

   
    heap.push({ "ORD10", "SKU1", 1, 1, 10, OrderStatus::PENDING });
    heap.push({ "ORD20", "SKU2", 1, 2, 20, OrderStatus::PENDING });
    heap.push({ "ORD30", "SKU3", 1, 3, 30, OrderStatus::PENDING });

    assert(heap.cancelOrder("ORD20"));
    assert(!heap.cancelOrder("ORD20")); 
    assert(heap.findById("ORD20") == nullptr);
    assert(heap.size() == 2);
    assert(heap.popMax(out) && out.orderId == "ORD30");
    assert(heap.popMax(out) && out.orderId == "ORD10");

    heap.push({ "ORD_A", "SKU1", 1, 1, 10, OrderStatus::PENDING });
    heap.push({ "ORD_B", "SKU2", 1, 2, 20, OrderStatus::PENDING });

    assert(!heap.updatePriority("ORD_A", 5)); 
    assert(heap.updatePriority("ORD_A", 3));  
    assert(heap.peekMax()->orderId == "ORD_A");

    assert(heap.updatePriority("ORD_A", 1));  
    assert(heap.peekMax()->orderId == "ORD_B");
    heap.popMax(out);
    heap.popMax(out);

    for (int i = 1; i <= 30; i++) {
        int prio = (i % 3) + 1;
        Order item{ "BATCH_" + std::to_string(i), "SKU_X", 1, prio, i * 10, OrderStatus::PENDING };
        assert(heap.push(item));
    }
    assert(heap.size() == 30);
    assert(heap.cancelOrder("BATCH_15"));
    assert(heap.updatePriority("BATCH_1", 3));

    Order prev;
    assert(heap.popMax(prev));
    while (!heap.empty()) {
        Order curr;
        assert(heap.popMax(curr));
        assert(prev.priority >= curr.priority);
        prev = curr;
    }
}

void testUndoStack() {
    UndoStack stack(100);
    UndoRecord rec;

    assert(stack.empty());
    assert(stack.size() == 0);
    assert(!stack.pop(rec));

    for (int i = 0; i < 105; i++) {
        UndoRecord item;
        item.type = ActionType::UPDATE_PRICE;
        item.targetSku = "SKU_" + std::to_string(i);
        stack.push(item);
    }

    assert(stack.size() == 100);
    assert(stack.pop(rec) && rec.targetSku == "SKU_104");

    while (stack.size() > 1) {
        assert(stack.pop(rec));
    }
    assert(stack.pop(rec) && rec.targetSku == "SKU_5");
    assert(stack.empty());

    UndoRecord extra;
    extra.type = ActionType::ADD_PRODUCT;
    extra.targetSku = "SKU_TEST";
    stack.push(extra);
    stack.clear();
    assert(stack.empty());
    assert(stack.size() == 0);
}
void testEdgeCases() {
    OrderHeap heap;
    Order out;

    heap.push({ "ONLY_1", "SKU1", 1, 2, 10, OrderStatus::PENDING });
    assert(heap.cancelOrder("ONLY_1"));
    assert(heap.empty());

    heap.push({ "TOP_1", "SKU1", 1, 3, 10, OrderStatus::PENDING });
    heap.push({ "SUB_2", "SKU2", 1, 2, 20, OrderStatus::PENDING });
    assert(heap.cancelOrder("TOP_1")); 
    assert(heap.peekMax()->orderId == "SUB_2");
    heap.popMax(out);

    for (int round = 0; round < 4; round++) {
        for (int i = 0; i < 20; i++) {
            std::string id = "CHURN_" + std::to_string(round) + "_" + std::to_string(i);
            assert(heap.push({ id, "SKU", 1, (i % 3) + 1, i, OrderStatus::PENDING }));
        }
        for (int i = 0; i < 20; i++) {
            std::string id = "CHURN_" + std::to_string(round) + "_" + std::to_string(i);
            assert(heap.cancelOrder(id));
        }
    }
    assert(heap.empty());

    heap.push({ "TIE_EARLY", "SKU1", 1, 1, 100, OrderStatus::PENDING });
    heap.push({ "TIE_LATE",  "SKU2", 1, 1, 200, OrderStatus::PENDING });
    assert(heap.updatePriority("TIE_LATE", 1));  
    assert(heap.updatePriority("TIE_LATE", 3));  
    assert(heap.updatePriority("TIE_EARLY", 3));
    assert(heap.peekMax()->orderId == "TIE_EARLY"); 

    UndoStack st(3);
    UndoRecord r;
    st.push({ ActionType::ADD_PRODUCT, Product{}, "A" });
    st.push({ ActionType::ADD_PRODUCT, Product{}, "B" });
    st.push({ ActionType::ADD_PRODUCT, Product{}, "C" });
    st.push({ ActionType::ADD_PRODUCT, Product{}, "D" }); 
    assert(st.pop(r) && r.targetSku == "D");           
    st.push({ ActionType::ADD_PRODUCT, Product{}, "E" }); 
    assert(st.pop(r) && r.targetSku == "E");
    assert(st.pop(r) && r.targetSku == "C");
    assert(st.pop(r) && r.targetSku == "B");
    assert(st.empty());
}
int main() {
    testOrderHeap();
    testUndoStack();
    testEdgeCases();
    cout << "thanh cong: tat ca testcase cho OrderHeap va UndoStack da chay thanh cong\n";
    return 0;
}
