# WEB_SPEC.md — Tầng Presentation Web (DSA_Electronics_Store)

## 1. Quy tắc khóa phạm vi (BẮT BUỘC)
- KHÔNG sửa, xóa hay di chuyển bất kỳ file nào trong: `include/core/`, `include/models/`, `include/persistence/`, `include/presentation/`, `src/persistence/`, `src/presentation/CliApp.cpp`, `src/main.cpp`, `tests/`, `.gitignore`, `benchmark_results.json`.
- KHÔNG chạy `git commit` hay `git push`.
- Chỉ được phép tạo/sửa file tại:
  1. `include/third_party/httplib.h` (thư viện `cpp-httplib` 1 file header)
  2. `src/presentation/web_server.cpp`
  3. Thư mục `web/` (`index.html`, `styles.css`, `app.js`)
- Toàn bộ logic tìm kiếm/lọc/sắp xếp/heap/undo phải chạy trong C++ `Engine`, KHÔNG viết lại thuật toán bằng JavaScript.
- KHÔNG bịa hoặc mô phỏng số liệu `dsa_ms` khi `benchmark_results.json` đang ở chế độ `baseline_only`.

## 2. Backend cầu nối C++ (`src/presentation/web_server.cpp`)
- Chạy HTTP server tại `http://localhost:8080`, phục vụ tĩnh thư mục `web/`.
- Khi khởi động: tự nạp 30 sản phẩm mẫu bằng `CsvStorage::generateMockProducts(30)` nếu chưa có file `data_products.csv`.
- Dùng cờ `#ifndef USE_REAL_ENGINE`: nhúng bản `Engine` stub tạm thời (giống `tests/test_cli.cpp`, kèm stub hàm tạo/hủy của `HashTable`, `Trie`, `UndoStack`) để biên dịch chạy ngay trên Windows MinGW `g++` với cờ `-lws2_32`. Khi biên dịch kèm `-DUSE_REAL_ENGINE` và `src/core/*.cpp` sẽ tự dùng lõi DSA thật.
- Danh sách REST API (trả về JSON):
  - `GET /api/products` (hỗ trợ query `?minPrice=&maxPrice=` và `?prefix=&limit=`)
  - `GET /api/products/:sku`
  - `POST /api/products` | `PUT /api/products/:sku/price` | `PUT /api/products/:sku/stock` | `DELETE /api/products/:sku`
  - `GET /api/orders` | `POST /api/orders` | `POST /api/orders/process` | `PUT /api/orders/:id/cancel` | `PUT /api/orders/:id/priority`
  - `POST /api/undo` | `POST /api/save`
  - `GET /api/benchmark` (đọc nguyên văn file `benchmark_results.json`)
- Mọi API nghiệp vụ trả thêm object `meta` để phục vụ hộp DSA Inspector:
  `{ "function": "Engine::...", "structure": "HashTable / PriceIndex / Trie / OrderHeap / UndoStack", "complexity": "O(...)", "elapsed_ms": 0.05, "engine_mode": "stub" | "real_dsa" }`

## 3. Giao diện Web (`web/`)
- Công nghệ: HTML5, CSS3, Vanilla JS, Chart.js (CDN). Không cần Node/npm build.
- Ngôn ngữ: 100% tiếng Việt có dấu.
- Thẩm mỹ: Giao diện sáng dịu mắt (Soft Light: nền `#F8FAFC`, thẻ trắng `#FFFFFF`, viền `#E2E8F0`, chữ `#1E293B`, màu nhấn xanh dương dịu `#2563EB`), có nút chuyển nhanh Sáng/Tối ở góc trên phải.
- Bố cục gồm 2 Tab chính:
  - **Tab 1 — Tương tác & Trực quan hóa:**
    - Cụm Kho hàng: Tra cứu SKU, Lọc khoảng giá, Gợi ý tiền tố (gõ là gọi API), Thêm/Sửa giá/Đổi tồn kho/Xóa, nút Hoàn tác (Undo) và Lưu CSV.
    - Cụm Đơn hàng: Tạo đơn (ưu tiên 1=Thường, 2=Ưu tiên, 3=Hỏa tốc), Xử lý đơn ưu tiên cao nhất, Hủy đơn, Nâng ưu tiên. Danh sách đơn `PENDING` làm nổi bật đơn đứng đầu hàng đợi (ưu tiên cao nhất, tạo sớm nhất).
    - **Hộp Hậu trường DSA (DSA Inspector):** Hiển thị thông tin từ `meta` của thao tác vừa bấm (hàm C++ gọi, cấu trúc dữ liệu, độ phức tạp lý thuyết, thời gian thực thi và trạng thái `Stub` / `DSA thật`). Có nút công tắc bật/tắt gọn trên thanh tiêu đề để ẩn đi khi không cần.
  - **Tab 2 — Bằng chứng hiệu năng (Benchmark):**
    - Đọc `/api/benchmark`, vẽ biểu đồ cột Chart.js cho 2 mốc `10.000` và `100.000` bản ghi ở 4 thao tác.
    - Nếu `dsa_ms` là `null`, chỉ vẽ cột Baseline thực đo và hiện ghi chú *"Chờ tích hợp DSA Core để đo đối chứng"*. Khi có cả 2 cột thì tự tính hệ số tăng tốc (`Speedup x lần`).
    - Kèm bảng đối chiếu độ phức tạp lý thuyết ngay bên dưới.