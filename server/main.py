import os
import json
from fastapi import FastAPI, HTTPException
from pydantic import BaseModel
import google.generativeai as genai
from dotenv import load_dotenv

# Load biến môi trường từ file .env
load_dotenv()

# Khởi tạo FastAPI
app = FastAPI(title="Rex AI Robot Server")

# Lấy API Key từ file .env (hoặc biến môi trường hệ thống)
GEMINI_API_KEY = os.getenv("GEMINI_API_KEY")
GROQ_API_KEY = os.getenv("GROQ_API_KEY")  # Dùng cho Giai đoạn 2

if GEMINI_API_KEY:
    genai.configure(api_key=GEMINI_API_KEY)
else:
    print("⚠️  CẢNH BÁO: Chưa thiết lập GEMINI_API_KEY trong file .env")

# Khởi tạo model Gemini Flash (Tối ưu tốc độ)
# Note: Bạn có thể đổi sang 'gemini-2.0-flash' nếu Google đã ra mắt
model = genai.GenerativeModel('gemini-1.5-flash')

# Định nghĩa các Schema theo Plan V3
class AskTextRequest(BaseModel):
    text: str

class RobotResponse(BaseModel):
    version: int = 1
    transcript: str = ""
    answer: str
    emotion: str
    action: str
    audio_format: str = "none"
    audio_base64: str = ""

# System Prompt Đạo Diễn (Bắt buộc trả về JSON)
SYSTEM_PROMPT = """Bạn là robot giáo dục thân thiện nói tiếng Việt.
Luôn trả về JSON hợp lệ, không markdown, không giải thích ngoài JSON.
Schema: {"text": string, "emotion": "neutral" | "happy" | "thinking" | "surprised" | "sad", "action": "none" | "wave_left" | "wave_right" | "wave_both" | "raise_both" | "clap" | "shrug"}
Quy tắc:
- text tối đa 3 câu, tiếng Việt tự nhiên, phù hợp học sinh.
- Nếu người dùng chào, dùng emotion happy và action wave_right hoặc wave_both.
- Nếu đang giải thích hoặc suy luận, dùng emotion thinking và action none hoặc shrug.
- Nếu khen ngợi học sinh, dùng emotion happy và action clap hoặc raise_both.
- Nếu câu hỏi buồn/khó, dùng emotion sad hoặc thinking và action none.
- Tuyệt đối không dùng action/emotion ngoài danh sách trên."""

@app.get("/healthz")
async def health_check():
    return {"status": "ok", "message": "Server is awake!"}

@app.post("/ask-text", response_model=RobotResponse)
async def ask_text(request: AskTextRequest):
    if not GEMINI_API_KEY:
        raise HTTPException(status_code=500, detail="Gemini API Key is missing")

    try:
        # Ghép Prompt
        prompt = f"{SYSTEM_PROMPT}\n\nNgười dùng nói: {request.text}"
        
        # Gọi Gemini API và ép kiểu trả về là JSON
        response = model.generate_content(
            prompt,
            generation_config=genai.types.GenerationConfig(
                response_mime_type="application/json",
            )
        )
        
        # 1. Parse JSON output
        try:
            ai_data = json.loads(response.text)
        except json.JSONDecodeError:
            print(f"Lỗi: Gemini không trả về JSON hợp lệ -> {response.text}")
            return RobotResponse(
                transcript=request.text,
                answer="Xin lỗi, hệ thống AI đang hơi bối rối.",
                emotion="sad",
                action="none"
            )

        # 2. Lấy dữ liệu và Validation (Phòng thủ)
        answer = ai_data.get("text", "...")
        emotion = ai_data.get("emotion", "neutral")
        action = ai_data.get("action", "none")
        
        # Kiểm tra độ dài câu trả lời để chống tràn RAM ESP32
        if len(answer) > 250:
            answer = answer[:247] + "..."
            print("Cảnh báo: Đã cắt ngắn câu trả lời vì quá dài!")
            
        # Kiểm tra Enum xem AI có "bịa" thêm hành động không
        valid_emotions = ["neutral", "happy", "thinking", "surprised", "sad"]
        valid_actions = ["none", "wave_left", "wave_right", "wave_both", "raise_both", "clap", "shrug"]
        
        if emotion not in valid_emotions: emotion = "neutral"
        if action not in valid_actions: action = "none"

        return RobotResponse(
            transcript=request.text,
            answer=answer,
            emotion=emotion,
            action=action
        )

    except Exception as e:
        print(f"Lỗi hệ thống: {e}")
        raise HTTPException(status_code=500, detail=str(e))
