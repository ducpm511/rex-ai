# Kế hoạch phát triển Robot Giáo dục AI (ESP32 + LLM) - Bản Chốt MVP Cuối Cùng

Mục tiêu: Xây dựng robot giáo dục AI dùng ESP32, giao tiếp tiếng Việt bằng giọng nói, hoạt động độc lập qua WiFi. Phiên bản này là **BẢN CHỐT KIẾN TRÚC CUỐI CÙNG**, tập trung xử lý triệt để các giới hạn vật lý của phần cứng (RAM, tiếng ồn servo) và tính khó lường của AI (LLM output) để đảm bảo mô hình MVP chạy mượt mà trong thực tế.

## 1. Kiến Trúc & Giao Thức (Half-duplex Push-to-talk)

*   **Luồng hoạt động:** Push-to-talk (Nhấn giữ nút để thu âm -> Thả ra gửi đi -> Nhận kết quả).
*   **JSON Base64 Payload:** Server nhúng trực tiếp file âm thanh (Base64) vào JSON trả về để ESP32 tải 1 lần duy nhất. 
    *   *Giới hạn RAM (PSRAM):* Base64 làm payload phình thêm ~33%. Để tránh tràn RAM khi parse, yêu cầu **AI trả lời tối đa 3 câu (tương đương âm thanh 8-12 giây)**. 
    *   *Định dạng âm thanh:* Bắt buộc dùng **MP3** (cho bản chạy thật ESP32) để file Base64 nhỏ nhất. **WAV** chỉ dùng ở Server/Postman lúc debug.

## 2. Phần Cứng Cơ Khí (2 Servo Arms)

*   **Bộ não:** **ESP32-S3** hoặc **WROVER** (Bắt buộc có PSRAM).
*   **Âm thanh:** Mic I2S (INMP441) + Amply I2S (MAX98357A) + Loa.
*   **Hiển thị:** Màn hình OLED I2C / TFT SPI.
*   **Chuyển động:** **2 Servo SG90** điều khiển tay trái / tay phải. Robot KHÔNG có khớp cổ.
*   *Lưu ý Action `clap`:* "Vỗ tay" chỉ hoạt động nếu cơ khí của tay robot có thể xoay ngang khép vào giữa ngực. Nếu tay chỉ thiết kế vung lên/xuống dọc thân, bắt buộc map `clap` sang hành động `wave_both`.

## 3. Server-side Validation (Bảo vệ tính ổn định của Server)

Server **KHÔNG ĐƯỢC tin tưởng 100%** vào output của Gemini. Phải có bước phòng thủ (Validation):
1.  Parse chuỗi output của Gemini bằng Schema Validator (VD: `Pydantic` trong Python).
2.  Nếu chuỗi trả về sai format hoặc thiếu trường `emotion`/`action` -> Server tự động Fallback về `neutral` và `none`.
3.  Nếu `text` quá dài (nguy cơ gây tràn RAM ESP32) -> Cắt bớt chuỗi text trước khi đẩy vào module TTS.

**Chuẩn JSON Server Trả Về:**
```json
{
  "version": 1,
  "transcript": "chào robot",
  "answer": "Chào bạn! Mình rất vui được học cùng bạn.",
  "emotion": "happy", 
  "action": "wave_right",
  "audio_format": "mp3",
  "audio_base64": "<chuỗi_base64_của_MP3>"
}
```
*   **Enum Cố định:**
    *   `emotion`: `neutral`, `happy`, `thinking`, `surprised`, `sad`.
    *   `action`: `none`, `wave_left`, `wave_right`, `wave_both`, `raise_both`, `clap`, `shrug`.

## 4. Firmware ESP32 (State Machine & Quy tắc Chống Ồn)

State Machine: `IDLE` -> `LISTENING` -> `UPLOADING` -> `THINKING` -> `SPEAKING` -> `IDLE` (Hoặc `ERROR`).

**Quy tắc Chống Ồn Tuyệt Đối (Noise Interference):**
*   **KHÔNG BAO GIỜ kích xung PWM cho Servo trong trạng thái `LISTENING`.** Tiếng rè và rung cơ khí của motor sẽ lọt thẳng vào Mic, làm nhiễu dữ liệu STT của Groq Whisper. 
*   Servo chỉ được phép chạy ở state `SPEAKING` hoặc các chế độ biểu diễn tĩnh.

**Chia Task Đa Nhiệm (Speaking State):**
Khi phát biểu, ESP32 phải chạy 3 task với mức độ ưu tiên (Priority) rõ ràng:
1.  *Audio Task (Ưu tiên CAO):* Giải mã MP3 Base64 từ bộ nhớ và đẩy ra I2S. (Chống vấp tiếng).
2.  *Display Task (Ưu tiên VỪA):* Vẽ lại hình ảnh cảm xúc trên OLED.
3.  *Servo Task (Ưu tiên THẤP):* Chạy chuyển động tay theo lệnh Action.

## 5. Hosting & Vận Hành (Cloud Free Tier)

*   Server host trên **Render Free Web Service**.
*   Tạo Endpoint `/healthz`. Dùng hệ thống scheduler bên ngoài ping mỗi 10 phút để hạn chế tình trạng ngủ đông (Cold start).
*   *Lưu ý môi trường:* Các dịch vụ API Free Tier (Groq, Gemini, Edge-TTS, Render) được xác định là môi trường Prototype/Hobby. Không cam kết độ sẵn sàng 24/7 như hệ thống Production.

## 6. Lộ Trình Triển Khai (Bắt đầu Code)

Mọi rủi ro đã được lường trước. Kế hoạch chốt để triển khai MVP:
1.  **Giai đoạn 1 (Server Text-Only):** Dựng FastAPI, tích hợp Gemini + Pydantic (xác thực JSON, fallback lỗi).
2.  **Giai đoạn 2 (Server Full Audio):** Tích hợp Groq (STT) và Edge-TTS. Ép luồng sinh MP3 mã hóa Base64. Test 100% Server bằng Postman.
3.  **Giai đoạn 3 (ESP32 Network):** Code ESP32 kết nối WiFi, làm nút bấm Push-to-talk, gửi POST Audio và Parse JSON.
4.  **Giai đoạn 4 (ESP32 Hardware):** Tích hợp thư viện giải mã MP3 (I2S), vẽ OLED và điều khiển PWM cho 2 Servo bằng FreeRTOS. Đo kiểm và tối ưu bộ nhớ.
