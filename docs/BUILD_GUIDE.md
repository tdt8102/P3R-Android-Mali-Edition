# Build launcher trên Linux

Dùng JDK 21, Python 3.12 với fonttools 4.69.1 và Gradle wrapper 8.14.3. Đặt JAVA_HOME, ANDROID_HOME và thêm Java, sdkmanager, adb vào PATH. Chạy tại gốc repo.

```sh
sdkmanager 'platforms;android-36' 'build-tools;35.0.0' 'ndk;28.2.13676358' 'cmake;3.22.1' platform-tools
python3 -m pip install fonttools==4.69.1
scripts/mali-baseline.sh
apk=android/app/build/outputs/apk/debug/nxnative-debug.apk
"$ANDROID_HOME/build-tools/35.0.0/apksigner" verify "$apk"
sha256sum "$apk"
adb devices
adb install -r "$apk"
scripts/mali-log.sh > "$HOME/p3r-mali.log"
```

Chọn đúng thiết bị bằng ANDROID_SERIAL nếu có nhiều máy. Mở app, quan sát màn hình đầu và dừng log bằng Ctrl+C. Lọc thông tin riêng tư trước khi chia sẻ. Cài đè giữ cấu hình cũ. Không nhập NUP trong bài thử này.

Script giới hạn hai worker Gradle, một profile, tắt LSFG. FakeEngine không cần stage. Packer thật trên Linux dùng peanuts/scripts/ondevice-stage.sh gọi android/ondevice/build.sh với zsh, CPython Android 3.14, .NET 10 và SPIRV-Tools. Chưa dựng stage này.

## Phase 2 · Vulkan Diagnostics

Dùng cùng JDK, Android SDK và NDK ở trên. Không cần Python, NUP, launcher hay stage. Từ thư mục gốc:

```sh
scripts/mali-diagnostics.sh
cd android/diagnostics/build/outputs/apk/debug
sha256sum -c SHA256SUMS
adb install -r diagnostics-debug.apk
adb shell am start -n com.p3r.mali.diagnostics/.MainActivity
adb logcat -d -s MaliDiagnostics:I
```

Có thể cài trực tiếp APK và mở **P3R Vulkan Diagnostics**. Đợi ảnh bốn ô xanh lam và cyan, kiểm tra báo cáo rồi chọn **Chia sẻ log**. Ứng dụng không yêu cầu Internet hoặc quyền đọc tệp. Chạy lại để xem kết quả có lặp lại. Khi chia sẻ, kiểm tra tên máy và chuỗi driver.

Trên Linux có Mesa lavapipe, GCC và AddressSanitizer, chạy `sh android/diagnostics/test-host.sh` để kiểm tra phần C ngoài Android. Mã thoát 0 yêu cầu cả mẫu buffer lẫn ảnh đúng. Hai probe bộ nhớ được báo cáo độc lập.
