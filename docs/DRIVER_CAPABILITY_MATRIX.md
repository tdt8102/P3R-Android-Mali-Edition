# Ma trận driver

| Đường chạy | Chính sách | Bằng chứng còn thiếu |
|---|---|---|
| Mali r49p1 | System khi cài mới bản dev | vendorID, driverID, remap, FD alias, BC1–7, ASTC, ClipDistance |
| PanVK | Chỉ chọn thủ công để đối chứng | cùng bộ probe và ảnh đọc lại |
| Adreno/Turnip | Giữ hành vi upstream ngoài package dev | kiểm thử hồi quy trên Adreno |

Chưa đo trên máy thật. Phase 2 ghi riêng driver yêu cầu và driver Vulkan thực tế, kể cả khi fallback. Nếu cả hai cách remap thất bại, giữ chặn readiness và đánh giá staging độc lập.

## Đọc báo cáo Phase 2

- driver.requested là system. driver.actual, driver.id, driver.info và driver.version lấy từ Vulkan. Không suy ra bản r49p1 chỉ từ tên GPU.
- Bảng định dạng hỏi khả năng sampling, lọc tuyến tính và transfer destination của optimal tiling. Mỗi dòng dùng một biến thể đại diện, không kiểm tra giải mã BCn.
- placed.remap thử map lại đúng địa chỉ khi cả extension và feature được công bố. SKIP không loại trừ đường không công bố mà readiness có thể thử.
- fd.alias kiểm tra vùng 64 KiB hai chiều, địa chỉ do hệ điều hành chọn. Chỉ ghi sau khi đối chiếu toàn bộ mapping. Không chứng minh khả năng thay thế vùng guest tại địa chỉ cố định.
- buffer.fill và render.rgba8 kiểm tra lệnh transfer, render pass clear và đọc lại. Không kiểm tra swapchain, shader game hay tốc độ khung hình.
