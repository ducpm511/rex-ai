# Danh sách tác vụ (Task List) - Robot Giáo Dục AI ESP32

## Giai đoạn 1: Server Text-Only (FastAPI + Gemini Validation)
- [x] Khởi tạo thư mục dự án server (Python)
- [x] Viết file `requirements.txt` (fastapi, uvicorn, google-generativeai, pydantic)
- [x] Cấu hình Pydantic Schema quy định Enum cho Emotion và Action
- [x] Viết logic gọi Gemini API, sử dụng Pydantic để ép kiểu JSON trả về.
- [x] Viết API endpoint `/ask-text` để test logic của AI.
- [x] Viết logic bảo vệ (Fallback/Cắt chuỗi) nếu AI trả về sai format hoặc quá dài.

## Giai đoạn 2: Server Full Audio (STT & TTS)
- [x] Thêm thư viện `groq`, `gtts` vào hệ thống.
- [x] Viết hàm gọi Groq API (STT) để chuyển file audio nhận được thành chữ.
- [x] Viết hàm gọi gTTS sinh file MP3 tiếng Việt từ text của Gemini.
- [x] Viết hàm chuyển đổi file MP3 sang chuỗi Base64.
- [x] Viết API endpoint chính `/ask-audio` tổng hợp STT -> Gemini -> TTS -> trả về JSON hoàn chỉnh.
- [x] Lấy API Key (Gemini + Groq) và dán vào file `.env`
- [x] Cài thư viện và chạy test server trên máy local

## Giai đoạn 3: Firmware ESP32 (Mạng & Giao tiếp)
- [x] Khởi tạo project PlatformIO cho board ESP32-S3 (DIYMORE 2.8" TFT).
- [x] Thiết lập kết nối WiFi.
- [x] Lập trình luồng Nút bấm / Cảm ứng (Push-to-talk).
- [x] Viết hàm HTTP Client POST gửi file âm thanh thô lên Server Render.
- [x] Viết hàm Parse JSON (dùng `ArduinoJson`) và giải mã mảng Base64 về định dạng nhị phân.

## Giai đoạn 4: Firmware ESP32 (Đa nhiệm & Ngoại vi)
- [x] Tích hợp bộ giải mã MP3 và cấu hình xuất âm thanh qua I2S (MAX98357A).
- [x] Cấu hình thư viện hiển thị (TFT_eSPI / Adafruit) và vẽ các khuôn mặt tương ứng với Emotion.
- [x] Cấu hình phần cứng PWM cho 2 Servo. Viết các hàm thực thi Action (`wave`, `clap`, `shrug`).
- [x] Tổ chức mã nguồn bằng FreeRTOS/State Machine: Khởi chạy các khối (Audio, Display, Servo) chạy nhịp nhàng trong trạng thái SPEAKING.
