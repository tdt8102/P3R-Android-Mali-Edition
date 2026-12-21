# Ma trận driver

| Đường chạy | Chính sách | Bằng chứng còn thiếu |
|---|---|---|
| Mali r49p1 | System khi cài mới bản dev | vendorID, driverID, remap, FD alias, BC1–7, ASTC, ClipDistance |
| PanVK | Chỉ chọn thủ công để đối chứng | cùng bộ probe và ảnh đọc lại |
| Adreno/Turnip | Giữ hành vi upstream ngoài package dev | kiểm thử hồi quy trên Adreno |

Chưa đo trên máy thật. Phase 2 ghi riêng driver yêu cầu và driver Vulkan thực tế, kể cả khi fallback. Nếu cả hai cách remap thất bại, giữ chặn readiness và đánh giá staging độc lập.
