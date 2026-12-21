# Đối chiếu mã nguồn

| Remote | Revision đã đọc |
|---|---|
| upstream · ducvd89/p3r-android | bdc6cf36899c3bc3329e5969da226af5711eb5d8 |
| mali-reference · Elphari97/MaliPeanutGPT · community-preview-3 | 9e2840f391d0bc3db26d04b95bfab159b35a8fb6 |
| peanuts · igawa6/peanuts-native | f96bf82a465bbf9f93af7d937a2ceaf6753ae175 |

Upstream 1.1.5 có 19 commit trong lịch sử main. Giữ LICENSE, LICENSE-MIT và android/NOTICE.md. Profile dm/games/040091C0232EE000/game.tsv có v262144, main d6c415c3d1ff71490b10784f46ec5c2a. Chưa kiểm tra tệp game.

NxApp gọi BundledDriver trong mọi process. Khi chưa có marker, mã gốc cài ZIP Turnip rồi gọi GpuDriver.select. Bản dev bỏ qua lời gọi này. DriverLaunch đọc giá trị DM_VK_DRIVER cuối cùng nên cần kiểm tra cả cấu hình cũ. MaliDriver nhận diện Arm và giải thích giới hạn placed map. Readiness và vka_readiness.c kiểm tra remap, FD alias và một số định dạng BC/ASTC. Tên GPU không chứng minh remap hoạt động.

Trong tám tệp Vulkan ưu tiên, CP3 khác bảy tệp, Peanuts khác năm tệp (dev, draw, mem, spvpatch, tex). vka_driver.c giống nhau. Peanuts 3f2142f2d liên quan cache địa chỉ. c2c3cb41b cập nhật thông tin PanVK G925, chưa chứng minh stock chạy P3R. Không thấy thay đổi readiness trong so sánh Peanuts.

CP3 vka_mem.c dùng DM_VK_MALI_STAGING để giữ vùng guest và ánh xạ buffer phụ. Đọc 598423e7e cho staging và GPU BCn, a6f063804 cho dirty tracking, a03ba009e cho vòng đời bộ nhớ. Tách từng cơ chế để đo đồng bộ, alias và chi phí RAM. Không lấy cả commit vì có thay đổi shader và profile ngoài phạm vi. Chưa tích hợp donor hay xác minh tương thích nhị phân. NUP chưa thuộc đường build fake.
