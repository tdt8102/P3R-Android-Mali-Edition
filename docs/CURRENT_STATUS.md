# Trạng thái ngày 21-12-2026

Phase 0 đã nhập lịch sử main upstream, giữ giấy phép, khóa revision và đối chiếu mã tĩnh trong MALI_SOURCE_AUDIT.md. main cục bộ giữ nguyên nguồn gốc. Nhánh mali/development chứa baseline. Chưa push.

Phase 1 đã build debug FakeEngine trên Linux và xác minh gói theo TEST_MATRIX.md. SHA-256 của lần build cục bộ là f29a048e3a962e958bc0f7a0da4e38ac2554023b0d44ce2c5a5fec2ebfb863cf. Có cảnh báo extractNativeLibs và API deprecated. Workflow chưa chạy trên GitHub.

ADB không liệt kê thiết bị. Còn thiếu kiểm thử launcher và thu log trên iQOO. Chưa thay Vulkan của game. Không có NUP và chưa build packer thật. Chưa xác nhận boot hoặc FPS.

## Phase 2 · 21-12-2026

Đã build P3R Vulkan Diagnostics 1.0, com.p3r.mali.diagnostics, arm64-v8a. SHA-256 c43983f77e5d5c6e61d49d50ff1704db59ffe1721097eac42ef2352612ed5cf7. Xem BUILD_GUIDE.md để chạy và DRIVER_CAPABILITY_MATRIX.md để đọc kết quả. Chưa thấy thiết bị ADB. Cần báo cáo iQOO trước khi quyết định fallback. Không chỉnh readiness hoặc mã Vulkan của game.
