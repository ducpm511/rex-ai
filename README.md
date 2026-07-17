# Rex AI - Robot Giáo Dục Thông Minh 🤖

Robot giáo dục sử dụng ESP32, màn hình biểu cảm và cánh tay Servo, tích hợp mô hình ngôn ngữ lớn (LLM) để giao tiếp bằng tiếng Việt. Phục vụ việc học tập cho học sinh với chi phí vận hành phần mềm bằng 0đ.

## Kiến Trúc

```
ESP32 (Push-to-talk)
  -> Gửi Audio WAV qua HTTP POST
  -> Server FastAPI (Render Free)
  -> Groq Whisper (STT)
  -> Gemini Flash (LLM)
  -> Edge-TTS (Tiếng Việt)
  -> Trả JSON {answer, emotion, action, audio_base64}
  -> ESP32 phát loa + đổi mặt + vẫy tay
```

## Công Nghệ Sử Dụng

| Thành phần | Công nghệ | Chi phí |
|---|---|---|
| STT (Nhận diện giọng nói) | Groq API (Whisper Large V3) | Free Tier |
| LLM (Trí tuệ nhân tạo) | Google Gemini Flash | Free Tier |
| TTS (Tạo giọng nói) | Edge-TTS (Microsoft) | Miễn phí |
| Server | Render Web Service | Free Tier |
| Vi điều khiển | ESP32-S3 / WROVER (PSRAM) | ~ |
| Hiển thị | OLED I2C / TFT SPI | ~ |
| Chuyển động | 2x Servo SG90 (Tay trái/phải) | ~ |

## Cài Đặt & Chạy Server

### Yêu cầu
- Python 3.10+
- API Key: [Gemini](https://aistudio.google.com/app/apikey) (miễn phí)

### Bước 1: Clone repo
```bash
git clone https://github.com/ducpm511/rex-ai.git
cd rex-ai/server
```

### Bước 2: Cài đặt thư viện
```bash
pip install -r requirements.txt
```

### Bước 3: Cấu hình API Key
Tạo file `.env` trong thư mục `server/` (copy từ file mẫu):
```bash
cp .env.example .env
```
Mở file `.env` và điền API Key của bạn vào.

### Bước 4: Chạy server
```bash
uvicorn main:app --reload
```
Mở trình duyệt tại `http://127.0.0.1:8000/docs` để test API.

## Cấu Trúc Thư Mục

```
rex-ai/
├── server/                  # Server Python (Bộ não)
│   ├── main.py              # FastAPI endpoints
│   ├── requirements.txt     # Thư viện Python
│   ├── .env.example         # Mẫu file biến môi trường
│   └── .env                 # API Keys (KHÔNG đẩy lên Git)
├── firmware/                # ESP32 firmware (sắp tới)
├── implementation_plan.md   # Kế hoạch kiến trúc
├── task.md                  # Danh sách tác vụ
├── danh_sach_mua_sam.md     # Danh sách linh kiện
└── README.md
```

## Tài Liệu
- [Kế hoạch triển khai](implementation_plan.md)
- [Danh sách tác vụ](task.md)
- [Danh sách linh kiện](danh_sach_mua_sam.md)

## Giấy Phép
MIT License
