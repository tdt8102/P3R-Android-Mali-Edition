# Kiểm thử

| Phép thử | Kết quả hoặc tiêu chí |
|---|---|
| assembleDebug | Build thành công, font 29 glyph |
| apksigner và aapt | Chữ ký v2 hợp lệ, com.p3r.mali.dev, P3R Mali Dev, arm64-v8a |
| Cài mới và mở app | Chưa chạy. Kiểm tra không tự chọn Turnip, không crash khi hủy chọn tệp |
| Log theo UID | Chưa có máy. Kiểm tra log launcher và process con |
| Vulkan | Chưa đo. Xem DRIVER_CAPABILITY_MATRIX.md |
| Game | Bị chặn. Kiểm tra hình, tiếng, điều khiển, texture, ánh sáng và save/load với packer thật |
| Stress 60 phút | Chưa chạy. Ghi FPS, 1% low, frame time, RAM và nhiệt theo thời gian |

## Phase 2

- assembleDebug, apksigner v2, zipalign 16 KiB và SHA-256 đã kiểm tra. Lint có 0 lỗi, 3 cảnh báo về phiên bản AGP, ChromeOS x86_64 và quy tắc sao lưu.
- Linux llvmpipe Mesa 25.2.8, AddressSanitizer, buffer đúng, 4096/4096 pixel đúng. Thiếu placed extension. FD export được nhưng dữ liệu offset 0 khác mapping Vulkan. Probe gốc gây crash khi giải phóng trên llvmpipe. Bản diagnostics dùng vka_fd_create và kiểm tra toàn bộ dữ liệu trước khi cho phép ghi, đã chạy lại không crash.
- Chưa thử Android thật. Trên iQOO chạy hai lần, so sánh thông tin GPU, ảnh, remap và alias. Thử chia sẻ log và mở lại app. Không suy ra kết quả Mali từ llvmpipe.
