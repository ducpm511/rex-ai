import os
import json
import base64
import asyncio
import logging
from io import BytesIO
from fastapi import FastAPI, HTTPException, UploadFile, File
from pydantic import BaseModel
import google.generativeai as genai
from groq import Groq
import edge_tts
from dotenv import load_dotenv

# Load biến môi trường từ file .env
load_dotenv()

# Cấu hình logging
logging.basicConfig(level=logging.INFO)
logger = logging.getLogger("rex-ai")

# Khởi tạo FastAPI
app = FastAPI(title="Rex AI Robot Server", version="0.2.0")

# ============================================================
# CẤU HÌNH API KEYS
# ============================================================
GEMINI_API_KEY = os.getenv("GEMINI_API_KEY")
GROQ_API_KEY = os.getenv("GROQ_API_KEY")

if GEMINI_API_KEY:
    genai.configure(api_key=GEMINI_API_KEY)
else:
    logger.warning("⚠️  Chưa thiết lập GEMINI_API_KEY trong file .env")

if GROQ_API_KEY:
    groq_client = Groq(api_key=GROQ_API_KEY)
else:
    groq_client = None
    logger.warning("⚠️  Chưa thiết lập GROQ_API_KEY trong file .env")

# Khởi tạo model Gemini Flash
model = genai.GenerativeModel('gemini-2.0-flash')

# ============================================================
# CẤU HÌNH GIỌNG NÓI TIẾNG VIỆT (Edge-TTS)
# ============================================================
# Giọng nữ miền Bắc: vi-VN-HoaiMyNeural
# Giọng nam miền Bắc: vi-VN-NamMinhNeural
TTS_VOICE = "vi-VN-HoaiMyNeural"

# ============================================================
# SCHEMA & VALIDATION
# ============================================================
VALID_EMOTIONS = ["neutral", "happy", "thinking", "surprised", "sad"]
VALID_ACTIONS = ["none", "wave_left", "wave_right", "wave_both", "raise_both", "clap", "shrug"]
MAX_ANSWER_LENGTH = 250  # Ký tự tối đa cho câu trả lời (chống tràn RAM ESP32)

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

# ============================================================
# SYSTEM PROMPT (ĐẠO DIỄN AI)
# ============================================================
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

# ============================================================
# HÀM XỬ LÝ CỐT LÕI
# ============================================================

def validate_gemini_output(ai_data: dict) -> tuple[str, str, str]:
    """Xác thực và chuẩn hóa output từ Gemini. Fallback nếu sai format."""
    answer = ai_data.get("text", "...")
    emotion = ai_data.get("emotion", "neutral")
    action = ai_data.get("action", "none")

    # Chống tràn RAM ESP32
    if len(answer) > MAX_ANSWER_LENGTH:
        answer = answer[:MAX_ANSWER_LENGTH - 3] + "..."
        logger.warning(f"Đã cắt ngắn câu trả lời ({len(answer)} ký tự)")

    # Fallback nếu AI bịa Enum
    if emotion not in VALID_EMOTIONS:
        logger.warning(f"Emotion không hợp lệ: '{emotion}' -> fallback 'neutral'")
        emotion = "neutral"
    if action not in VALID_ACTIONS:
        logger.warning(f"Action không hợp lệ: '{action}' -> fallback 'none'")
        action = "none"

    return answer, emotion, action


async def call_gemini(user_text: str) -> tuple[str, str, str]:
    """Gọi Gemini API, parse JSON và validate. Trả về (answer, emotion, action)."""
    prompt = f"{SYSTEM_PROMPT}\n\nNgười dùng nói: {user_text}"

    response = model.generate_content(
        prompt,
        generation_config=genai.types.GenerationConfig(
            response_mime_type="application/json",
        )
    )

    try:
        ai_data = json.loads(response.text)
    except json.JSONDecodeError:
        logger.error(f"Gemini trả về JSON không hợp lệ: {response.text}")
        return ("Xin lỗi, mình đang hơi bối rối.", "sad", "none")

    return validate_gemini_output(ai_data)


async def call_groq_stt(audio_bytes: bytes, filename: str = "audio.wav") -> str:
    """Gọi Groq Whisper API để chuyển giọng nói thành văn bản tiếng Việt."""
    if not groq_client:
        raise HTTPException(status_code=500, detail="Groq API Key is missing")

    transcription = groq_client.audio.transcriptions.create(
        file=(filename, audio_bytes),
        model="whisper-large-v3",
        language="vi",
        response_format="text",
    )

    transcript = transcription.strip()
    logger.info(f"📝 STT transcript: {transcript}")
    return transcript


async def call_edge_tts(text: str) -> bytes:
    """Gọi Edge-TTS để chuyển văn bản thành file MP3 tiếng Việt."""
    communicate = edge_tts.Communicate(text, TTS_VOICE)
    audio_buffer = BytesIO()

    async for chunk in communicate.stream():
        if chunk["type"] == "audio":
            audio_buffer.write(chunk["data"])

    mp3_bytes = audio_buffer.getvalue()
    logger.info(f"🔊 TTS tạo file MP3: {len(mp3_bytes)} bytes")
    return mp3_bytes


def encode_audio_base64(audio_bytes: bytes) -> str:
    """Mã hóa file âm thanh (MP3) sang chuỗi Base64."""
    return base64.b64encode(audio_bytes).decode("utf-8")


# ============================================================
# API ENDPOINTS
# ============================================================

@app.get("/healthz")
async def health_check():
    """Kiểm tra trạng thái server (dùng cho Render ping chống ngủ đông)."""
    return {"status": "ok", "message": "Rex AI Server is awake! 🤖"}


@app.post("/ask-text", response_model=RobotResponse)
async def ask_text(request: AskTextRequest):
    """Nhận câu hỏi dạng text, trả về JSON (có audio MP3 Base64).
    Dùng để test logic AI mà không cần mic/ESP32."""
    if not GEMINI_API_KEY:
        raise HTTPException(status_code=500, detail="Gemini API Key is missing")

    try:
        # 1. Gọi Gemini
        answer, emotion, action = await call_gemini(request.text)
        logger.info(f"🤖 AI: {answer} | emotion={emotion} | action={action}")

        # 2. Tạo giọng nói bằng Edge-TTS
        mp3_bytes = await call_edge_tts(answer)

        # 3. Mã hóa Base64
        audio_b64 = encode_audio_base64(mp3_bytes)

        return RobotResponse(
            transcript=request.text,
            answer=answer,
            emotion=emotion,
            action=action,
            audio_format="mp3",
            audio_base64=audio_b64,
        )

    except Exception as e:
        logger.error(f"Lỗi /ask-text: {e}")
        raise HTTPException(status_code=500, detail=str(e))


@app.post("/ask-audio", response_model=RobotResponse)
async def ask_audio(file: UploadFile = File(...)):
    """Endpoint chính cho ESP32: Nhận file audio WAV, trả về JSON đầy đủ.
    Luồng: Audio -> Groq STT -> Gemini LLM -> Edge-TTS -> MP3 Base64 JSON."""
    if not GEMINI_API_KEY:
        raise HTTPException(status_code=500, detail="Gemini API Key is missing")
    if not groq_client:
        raise HTTPException(status_code=500, detail="Groq API Key is missing")

    try:
        # 0. Đọc file audio từ ESP32
        audio_bytes = await file.read()
        logger.info(f"🎤 Nhận file audio: {file.filename}, {len(audio_bytes)} bytes")

        # 1. STT: Chuyển giọng nói thành text (Groq Whisper)
        transcript = await call_groq_stt(audio_bytes, file.filename or "audio.wav")

        if not transcript:
            return RobotResponse(
                transcript="",
                answer="Mình không nghe rõ, bạn nói lại nhé!",
                emotion="surprised",
                action="shrug",
            )

        # 2. LLM: Hỏi Gemini
        answer, emotion, action = await call_gemini(transcript)
        logger.info(f"🤖 AI: {answer} | emotion={emotion} | action={action}")

        # 3. TTS: Tạo giọng nói tiếng Việt
        mp3_bytes = await call_edge_tts(answer)

        # 4. Encode Base64
        audio_b64 = encode_audio_base64(mp3_bytes)

        return RobotResponse(
            version=1,
            transcript=transcript,
            answer=answer,
            emotion=emotion,
            action=action,
            audio_format="mp3",
            audio_base64=audio_b64,
        )

    except Exception as e:
        logger.error(f"Lỗi /ask-audio: {e}")
        raise HTTPException(status_code=500, detail=str(e))
