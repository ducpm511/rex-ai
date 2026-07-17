# Danh sách tác vụ (Task List) - Robot Giáo Dục AI ESP32

## Giai đoạn 1: Server Text-Only (FastAPI + Gemini Validation)
- [ ] Khởi tạo thư mục dự án server (Python)
- [ ] Viết file `requirements.txt` (fastapi, uvicorn, google-generativeai, pydantic)
- [ ] Cấu hình Pydantic Schema quy định Enum cho Emotion và Action
- [ ] Viết logic gọi Gemini API, sử dụng Pydantic để ép kiểu JSON trả về.
- [ ] Viết API endpoint `/ask-text` để test logic của AI.
- [ ] Viết logic bảo vệ (Fallback/Cắt chuỗi) nếu AI trả về sai format hoặc quá dài.

## Giai đoạn 2: Server Full Audio (STT & TTS)
- [ ] Thêm thư viện `groq`, `edge-tts` vào hệ thống.
- [ ] Viết hàm gọi Groq API (STT) để chuyển file audio nhận được thành chữ.
- [ ] Viết hàm gọi Edge-TTS sinh file MP3 tiếng Việt từ text của Gemini.
- [ ] Viết hàm chuyển đổi file MP3 sang chuỗi Base64.
- [ ] Viết API endpoint chính `/ask-audio` tổng hợp STT -> Gemini -> TTS -> trả về JSON hoàn chỉnh.

## Giai đoạn 3: Firmware ESP32 (Mạng & Giao tiếp)
- [ ] Khởi tạo project PlatformIO cho board ESP32.
- [ ] Thiết lập kết nối WiFi.
- [ ] Lập trình luồng Nút bấm (Push-to-talk).
- [ ] Viết hàm HTTP Client POST gửi file âm thanh thô lên Server Render.
- [ ] Viết hàm Parse JSON (dùng `ArduinoJson`) và giải mã mảng Base64 về định dạng nhị phân.

## Giai đoạn 4: Firmware ESP32 (Đa nhiệm & Ngoại vi)
- [ ] Tích hợp bộ giải mã MP3 và cấu hình xuất âm thanh qua I2S (MAX98357A).
- [ ] Cấu hình thư viện hiển thị (TFT_eSPI / Adafruit) và vẽ các khuôn mặt tương ứng với Emotion.
- [ ] Cấu hình phần cứng PWM cho 2 Servo. Viết các hàm thực thi Action (`wave`, `clap`, `shrug`).
- [ ] Tổ chức mã nguồn bằng FreeRTOS: Khởi chạy 3 Task (Audio, Display, Servo) chạy song song trong trạng thái SPEAKING.
