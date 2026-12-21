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
