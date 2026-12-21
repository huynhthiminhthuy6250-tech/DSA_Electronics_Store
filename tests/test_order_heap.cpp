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
    const Order* archivedProcessed = heap.findById("ORD000");
    assert(archivedProcessed != nullptr && archivedProcessed->status == OrderStatus::PROCESSED);
    assert(heap.popMax(out) && out.orderId == "ORD003");
    assert(heap.popMax(out) && out.orderId == "ORD001");
    assert(heap.popMax(out) && out.orderId == "ORD002");
    assert(heap.empty());

   
    heap.push({ "ORD10", "SKU1", 1, 1, 10, OrderStatus::PENDING });
    heap.push({ "ORD20", "SKU2", 1, 2, 20, OrderStatus::PENDING });
    heap.push({ "ORD30", "SKU3", 1, 3, 30, OrderStatus::PENDING });

    assert(heap.cancelOrder("ORD20"));
    assert(!heap.cancelOrder("ORD20"));
    const Order* archivedCancelled = heap.findById("ORD20");
    assert(archivedCancelled != nullptr && archivedCancelled->status == OrderStatus::CANCELLED);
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
void testCancelMiddleForcesSiftUp() {
    OrderHeap heap;
    // Cấu trúc heap 7 nút:
    // index 0: R0(p3, t10)
    // index 1: L1(p2, t100)       index 2: R2(p3, t20)
    // index 3: L1_A(p1, t300)     index 4: L1_B(p1, t400)
    // index 5: R2_A(p3, t30)      index 6: R2_B(p3, t40)
    assert(heap.push({ "R0",   "SKU0", 1, 3, 10,  OrderStatus::PENDING }));
    assert(heap.push({ "L1",   "SKU1", 1, 2, 100, OrderStatus::PENDING }));
    assert(heap.push({ "R2",   "SKU2", 1, 3, 20,  OrderStatus::PENDING }));
    assert(heap.push({ "L1_A", "SKU3", 1, 1, 300, OrderStatus::PENDING }));
    assert(heap.push({ "L1_B", "SKU4", 1, 1, 400, OrderStatus::PENDING }));
    assert(heap.push({ "R2_A", "SKU5", 1, 3, 30,  OrderStatus::PENDING }));
    assert(heap.push({ "R2_B", "SKU6", 1, 3, 40,  OrderStatus::PENDING }));

    // Hủy nút giữa L1_A (index 3): R2_B (p3, t40) từ cuối heap dời lên index 3,
    // lớn hơn cha L1 (p2, t100) nên bắt buộc phải chạy siftUp(3).
    assert(heap.cancelOrder("L1_A"));

    const Order* cancelled = heap.findById("L1_A");
    assert(cancelled != nullptr && cancelled->status == OrderStatus::CANCELLED);
    const Order* moved = heap.findById("R2_B");
    assert(moved != nullptr && moved->status == OrderStatus::PENDING);
    const Order* parent = heap.findById("L1");
    assert(parent != nullptr && parent->status == OrderStatus::PENDING);

    Order out;
    const std::string expected[] = { "R0", "R2", "R2_A", "R2_B", "L1", "L1_B" };
    for (int i = 0; i < 6; i++) {
        assert(heap.popMax(out) && out.orderId == expected[i]);
        assert(out.status == OrderStatus::PROCESSED);
    }
    assert(heap.empty());
}

void testBulkLoadMixedStatuses() {
    OrderHeap heap;
    assert(heap.push({ "OLD_DUMMY", "SKU_OLD", 1, 3, 1, OrderStatus::PENDING }));

    std::vector<Order> batch = {
        { "P_LOW",       "SKU1", 1, 1, 50,  OrderStatus::PENDING },
        { "P_MID",       "SKU2", 1, 2, 40,  OrderStatus::PENDING },
        { "P_HI_LATE",   "SKU3", 1, 3, 200, OrderStatus::PENDING },
        { "P_HI_TIE_B",  "SKU4", 1, 3, 100, OrderStatus::PENDING },
        { "P_HI_TIE_A",  "SKU5", 1, 3, 100, OrderStatus::PENDING },
        { "ARCH_PROC",   "SKU6", 2, 3, 1,   OrderStatus::PROCESSED },
        { "ARCH_CANCEL", "SKU7", 1, 3, 2,   OrderStatus::CANCELLED },
        { "",            "SKU8", 1, 3, 3,   OrderStatus::PENDING },    // Không hợp lệ
        { "P_MID",       "SKU9", 5, 3, 1,   OrderStatus::PENDING }     // Trùng orderId
    };

    heap.bulkLoad(batch);

    // Đã xóa dữ liệu cũ và lọc đúng 5 đơn PENDING hợp lệ, không trùng
    assert(heap.findById("OLD_DUMMY") == nullptr);
    assert(heap.findById("") == nullptr);
    assert(heap.size() == 5);

    // Tra cứu được đủ cả 3 trạng thái
    assert(heap.findById("P_LOW") != nullptr && heap.findById("P_LOW")->status == OrderStatus::PENDING);
    assert(heap.findById("ARCH_PROC") != nullptr && heap.findById("ARCH_PROC")->status == OrderStatus::PROCESSED);
    assert(heap.findById("ARCH_CANCEL") != nullptr && heap.findById("ARCH_CANCEL")->status == OrderStatus::CANCELLED);

    // getAll trả về đủ cả 3 trạng thái (5 PENDING + 1 PROCESSED + 1 CANCELLED)
    std::vector<Order> all = heap.getAll();
    assert(all.size() == 7);
    int pendingCount = 0, processedCount = 0, cancelledCount = 0;
    for (size_t i = 0; i < all.size(); i++) {
        if (all[i].status == OrderStatus::PENDING) pendingCount++;
        else if (all[i].status == OrderStatus::PROCESSED) processedCount++;
        else if (all[i].status == OrderStatus::CANCELLED) cancelledCount++;
    }
    assert(pendingCount == 5 && processedCount == 1 && cancelledCount == 1);

    // popMax chỉ rút đơn PENDING đúng thứ tự tie-break 3 cấp
    Order out;
    const std::string expected[] = { "P_HI_TIE_A", "P_HI_TIE_B", "P_HI_LATE", "P_MID", "P_LOW" };
    for (int i = 0; i < 5; i++) {
        assert(heap.popMax(out) && out.orderId == expected[i]);
        assert(out.status == OrderStatus::PROCESSED);
    }
    assert(heap.empty());
    assert(!heap.popMax(out));
}

void testPushInvalidAndArchivedDuplicates() {
    OrderHeap heap;
    Order out;

    // Các đơn không hợp lệ
    assert(!heap.push({ "", "SKU1", 1, 1, 10, OrderStatus::PENDING }));
    assert(!heap.push({ "BAD_SKU", "", 1, 1, 10, OrderStatus::PENDING }));
    assert(!heap.push({ "BAD_QTY", "SKU1", 0, 1, 10, OrderStatus::PENDING }));
    assert(!heap.push({ "BAD_QTY2", "SKU1", -3, 1, 10, OrderStatus::PENDING }));
    assert(!heap.push({ "BAD_PRIO_LO", "SKU1", 1, 0, 10, OrderStatus::PENDING }));
    assert(!heap.push({ "BAD_PRIO_HI", "SKU1", 1, 4, 10, OrderStatus::PENDING }));
    assert(heap.empty());

    // Đơn PENDING sau đó popMax -> PROCESSED, push lại phải trả false
    assert(heap.push({ "O_PROC", "SKU1", 1, 2, 10, OrderStatus::PENDING }));
    assert(heap.popMax(out) && out.orderId == "O_PROC");
    assert(!heap.push({ "O_PROC", "SKU1", 1, 2, 20, OrderStatus::PENDING }));

    // Đơn PENDING sau đó cancelOrder -> CANCELLED, push lại phải trả false
    assert(heap.push({ "O_CANC", "SKU1", 1, 2, 15, OrderStatus::PENDING }));
    assert(heap.cancelOrder("O_CANC"));
    assert(!heap.push({ "O_CANC", "SKU1", 1, 2, 25, OrderStatus::PENDING }));

    // Push thẳng đơn PROCESSED / CANCELLED: vào archivedOrders_, không vào heap_
    assert(heap.push({ "DIRECT_PROC", "SKU2", 1, 3, 5, OrderStatus::PROCESSED }));
    assert(heap.push({ "DIRECT_CANC", "SKU3", 1, 3, 6, OrderStatus::CANCELLED }));
    assert(heap.size() == 0);
    assert(heap.empty());
    assert(heap.findById("DIRECT_PROC") != nullptr && heap.findById("DIRECT_PROC")->status == OrderStatus::PROCESSED);
    assert(heap.findById("DIRECT_CANC") != nullptr && heap.findById("DIRECT_CANC")->status == OrderStatus::CANCELLED);
    assert(!heap.push({ "DIRECT_PROC", "SKU2", 1, 3, 9, OrderStatus::PENDING }));
    assert(!heap.push({ "DIRECT_CANC", "SKU3", 1, 3, 9, OrderStatus::PENDING }));
}

void testErrorMessages() {
    OrderHeap heap;
    Order out;
    std::string err;

    assert(heap.push({ "PROC_1", "SKU1", 1, 3, 10, OrderStatus::PENDING }));
    assert(heap.push({ "CANC_1", "SKU2", 1, 2, 20, OrderStatus::PENDING }));
    assert(heap.popMax(out) && out.orderId == "PROC_1");
    assert(heap.cancelOrder("CANC_1"));

    // Không tồn tại
    err.clear();
    assert(!heap.cancelOrder("NO_SUCH", &err));
    assert(err == "Khong tim thay don hang");

    err.clear();
    assert(!heap.updatePriority("NO_SUCH", 2, &err));
    assert(err == "Khong tim thay don hang");

    // Đã PROCESSED
    err.clear();
    assert(!heap.cancelOrder("PROC_1", &err));
    assert(err == "Don hang da duoc xu ly hoac da huy");

    err.clear();
    assert(!heap.updatePriority("PROC_1", 1, &err));
    assert(err == "Don hang da duoc xu ly hoac da huy");

    // Đã CANCELLED
    err.clear();
    assert(!heap.cancelOrder("CANC_1", &err));
    assert(err == "Don hang da duoc xu ly hoac da huy");

    err.clear();
    assert(!heap.updatePriority("CANC_1", 3, &err));
    assert(err == "Don hang da duoc xu ly hoac da huy");

    // Mức ưu tiên không hợp lệ
    err.clear();
    assert(!heap.updatePriority("NO_SUCH", 0, &err));
    assert(err == "Muc uu tien khong hop le (chi nhan 1..3)");

    err.clear();
    assert(!heap.updatePriority("PROC_1", 4, &err));
    assert(err == "Muc uu tien khong hop le (chi nhan 1..3)");
}

void testSingleElementPopAndCancel() {
    // Edge case: popMax khi heap chỉ còn đúng 1 phần tử
    {
        OrderHeap heap;
        Order out;
        assert(heap.push({ "SOLO_POP", "SKU1", 1, 2, 10, OrderStatus::PENDING }));
        assert(heap.popMax(out) && out.orderId == "SOLO_POP" && out.status == OrderStatus::PROCESSED);
        assert(heap.empty());
        assert(heap.size() == 0);
        assert(heap.peekMax() == nullptr);
        assert(!heap.popMax(out));
        const Order* found = heap.findById("SOLO_POP");
        assert(found != nullptr && found->status == OrderStatus::PROCESSED);
        assert(heap.getAll().size() == 1);
    }

    // Edge case: cancelOrder khi heap chỉ còn đúng 1 phần tử
    {
        OrderHeap heap;
        Order out;
        assert(heap.push({ "SOLO_CANCEL", "SKU1", 1, 2, 10, OrderStatus::PENDING }));
        assert(heap.cancelOrder("SOLO_CANCEL"));
        assert(heap.empty());
        assert(heap.size() == 0);
        assert(heap.peekMax() == nullptr);
        assert(!heap.popMax(out));
        const Order* found = heap.findById("SOLO_CANCEL");
        assert(found != nullptr && found->status == OrderStatus::CANCELLED);
        assert(heap.getAll().size() == 1);
    }
}

int main() {
    testOrderHeap();
    testUndoStack();
    testEdgeCases();
    testCancelMiddleForcesSiftUp();
    testBulkLoadMixedStatuses();
    testPushInvalidAndArchivedDuplicates();
    testErrorMessages();
    testSingleElementPopAndCancel();
    cout << "thanh cong: tat ca testcase cho OrderHeap va UndoStack da chay thanh cong\n";
    return 0;
}
