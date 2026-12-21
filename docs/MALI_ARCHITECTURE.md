# Ranh giới triển khai

Phase 1 dùng launcher Peanuts, một profile và FakeEngine. Bản dev bỏ qua cài Turnip tự động ở NxApp. Giữ nguyên lựa chọn thủ công và readiness. Không dùng kết quả launcher để suy ra khả năng chạy host.

Khi có dữ liệu hợp pháp, luồng dự kiến là NUP → packer native → host ARM64/HLE → Sage/NVN2 → Vulkan. Giữ profile, UE4 và các sửa lỗi P3R tại upstream. Phase 2 phải đo extension, remap thật, định dạng và ảnh thử trước khi chọn backend. Chỉ thử staging sau khi chứng minh cần fallback. Kiểm tra cả ghi CPU → đọc GPU và ghi GPU → đọc CPU trước khi tối ưu dirty ranges.

## Phase 2

Gradle project riêng dùng libvulkan hệ thống và hai header probe upstream. Không link host, không gọi readiness, không tải driver tùy chỉnh. Render pass RGBA8 ngoài màn hình, copy về buffer và kiểm tra từng pixel. UI chỉ hiển thị dữ liệu đọc lại. Báo cáo chia sẻ thủ công.
