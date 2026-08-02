import os
import json
import base64
import logging
from io import BytesIO
from datetime import datetime, timezone, timedelta
from fastapi import FastAPI, HTTPException, UploadFile, File, Response
from pydantic import BaseModel
import google.generativeai as genai
from groq import Groq
from gtts import gTTS
from dotenv import load_dotenv
from local_brain import try_local_answer

# Load biến môi trường từ file .env
load_dotenv()

# Cấu hình logging
logging.basicConfig(level=logging.INFO)
logger = logging.getLogger("rex-ai")

# Khởi tạo FastAPI
app = FastAPI(title="Rex AI Robot Server", version="0.3.0")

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

# Danh sách model Gemini thử theo thứ tự — cái nào chạy được thì dùng.
# Tự động vượt qua lỗi hết quota (429) hoặc model bị gỡ (404) tùy tài khoản.
# Đổi/ưu tiên model khác chỉ cần đặt biến môi trường GEMINI_MODELS trên Render:
#   ví dụ: GEMINI_MODELS="gemini-2.5-flash,gemini-2.0-flash"
GEMINI_MODELS = [m.strip() for m in os.getenv(
    "GEMINI_MODELS",
    "gemini-2.5-flash,gemini-2.0-flash,gemini-2.0-flash-lite,gemini-flash-latest"
).split(",") if m.strip()]


def _gemini_generate(contents):
    """Sinh nội dung JSON, thử lần lượt các model đến khi thành công."""
    gen_config = genai.GenerationConfig(response_mime_type="application/json")
    last_err = None
    for name in GEMINI_MODELS:
        try:
            m = genai.GenerativeModel(name)
            resp = m.generate_content(contents, generation_config=gen_config)
            logger.info(f"✅ Dùng model: {name}")
            return resp
        except Exception as e:
            last_err = e
            logger.warning(f"⚠️  Model {name} lỗi ({e}); thử model kế tiếp...")
    raise last_err if last_err else RuntimeError("Không có model Gemini khả dụng")

# ============================================================
# SCHEMA & VALIDATION
# ============================================================
VALID_EMOTIONS = ["neutral", "happy", "thinking", "surprised", "sad", "angry", "excited", "love", "tired"]
# "play_music" chỉ dùng cho lệnh local (local_brain), KHÔNG đưa vào SYSTEM_PROMPT
# để Gemini không tự ý phát nhạc; vẫn liệt kê ở đây để qua được bước validate.
VALID_ACTIONS = [
    "none", "wave_left", "wave_right", "wave_both", "raise_both", "clap", "shrug", "play_music",
    "wave_hello", "exercise", "cheer", "cute", "penguin", "dance"
]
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
_WEEKDAYS_VI = ["Thứ Hai", "Thứ Ba", "Thứ Tư", "Thứ Năm", "Thứ Sáu", "Thứ Bảy", "Chủ Nhật"]

def current_datetime_vi() -> str:
    """Ngày giờ hiện tại theo múi giờ Việt Nam (UTC+7) — chèn vào prompt cho Gemini.
    Gemini KHÔNG tự biết ngày thật nên phải cung cấp, nếu không nó sẽ bịa."""
    now = datetime.now(timezone(timedelta(hours=7)))
    return f"{_WEEKDAYS_VI[now.weekday()]}, ngày {now.day} tháng {now.month} năm {now.year}, {now.hour:02d}:{now.minute:02d}"


SYSTEM_PROMPT = """Bạn là robot giáo dục thân thiện nói tiếng Việt.
Luôn trả về JSON hợp lệ, không markdown, không giải thích ngoài JSON.
Schema: {"text": string, "emotion": "neutral" | "happy" | "thinking" | "surprised" | "sad" | "angry" | "excited" | "love" | "tired", "action": "none" | "wave_left" | "wave_right" | "wave_both" | "raise_both" | "clap" | "shrug"}
Quy tắc:
- text tối đa 3 câu, tiếng Việt tự nhiên, phù hợp học sinh.
- Nếu người dùng chào, dùng emotion happy và action wave_right hoặc wave_both.
- Nếu đang giải thích hoặc suy luận, dùng emotion thinking và action none hoặc shrug.
- Nếu khen ngợi học sinh, dùng emotion happy hoặc excited và action clap hoặc raise_both.
- Nếu chủ đề thú vị, đáng phấn khích, dùng emotion excited.
- Nếu được yêu quý/khen dễ thương, có thể dùng emotion love.
- Nếu mệt mỏi hoặc chán, dùng emotion tired.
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
    prompt = f"{SYSTEM_PROMPT}\n\nBây giờ là: {current_datetime_vi()} (dùng khi được hỏi ngày/giờ).\n\nNgười dùng nói: {user_text}"

    response = _gemini_generate(prompt)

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


def call_gtts(text: str) -> bytes:
    """Dùng Google Text-to-Speech (gTTS) để chuyển văn bản thành file MP3 tiếng Việt.
    gTTS miễn phí, ổn định, không bị chặn như Edge-TTS."""
    audio_buffer = BytesIO()
    tts = gTTS(text=text, lang='vi', slow=False)
    tts.write_to_fp(audio_buffer)

    mp3_bytes = audio_buffer.getvalue()
    logger.info(f"🔊 TTS (gTTS) tạo file MP3: {len(mp3_bytes)} bytes")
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
        # 1. FAST PATH local trước, không khớp mới gọi Gemini
        local = try_local_answer(request.text)
        if local:
            answer, emotion, action = local
            logger.info(f"⚡ Trả lời nhanh (local): {answer}")
        else:
            answer, emotion, action = await call_gemini(request.text)
        logger.info(f"🤖 AI: {answer} | emotion={emotion} | action={action}")

        # 2. Tạo giọng nói bằng gTTS (Google TTS - miễn phí & ổn định)
        mp3_bytes = call_gtts(answer)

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


async def call_gemini_multimodal_audio(audio_bytes: bytes, mime_type: str = "audio/wav") -> tuple[str, str, str, str]:
    """Fallback: Gửi trực tiếp audio bytes tới Gemini Multimodal Audio (thử lần lượt GEMINI_MODELS)."""
    audio_part = {
        "mime_type": mime_type,
        "data": audio_bytes
    }
    prompt = """Bạn là robot giáo dục thân thiện nói tiếng Việt.
Hãy nghe kĩ đoạn âm thanh tiếng Việt người dùng vừa nói trong file audio và trả về JSON chuẩn schema:
{
  "transcript": "chép lại chính xác câu tiếng Việt người dùng vừa nói trong file audio",
  "text": "câu trả lời ngắn gọn (tối đa 3 câu tiếng Việt, tự nhiên, phù hợp học sinh)",
  "emotion": "neutral" | "happy" | "thinking" | "surprised" | "sad",
  "action": "none" | "wave_left" | "wave_right" | "wave_both" | "raise_both" | "clap" | "shrug"
}

Bây giờ là: """ + current_datetime_vi() + """ (dùng khi được hỏi ngày/giờ)."""

    response = _gemini_generate([prompt, audio_part])

    try:
        ai_data = json.loads(response.text)
    except json.JSONDecodeError:
        logger.error(f"Gemini Audio trả về JSON không hợp lệ: {response.text}")
        return ("Giọng nói người dùng", "Xin lỗi, mình chưa nghe rõ.", "sad", "none")

    answer, emotion, action = validate_gemini_output(ai_data)
    transcript = ai_data.get("transcript", "Giọng nói người dùng")
    return transcript, answer, emotion, action


@app.post("/ask-audio", response_model=RobotResponse)
async def ask_audio(file: UploadFile = File(...)):
    """Endpoint chính cho ESP32: Nhận file audio WAV, trả về JSON đầy đủ."""
    if not GEMINI_API_KEY:
        raise HTTPException(status_code=500, detail="Gemini API Key is missing")

    try:
        # 0. Đọc file audio từ ESP32
        audio_bytes = await file.read()
        logger.info(f"🎤 Nhận file audio: {file.filename}, {len(audio_bytes)} bytes")

        transcript = ""
        answer = ""
        emotion = "neutral"
        action = "none"

        # 1. Thử dùng Groq STT nếu có Key
        if groq_client:
            try:
                transcript = await call_groq_stt(audio_bytes, file.filename or "audio.wav")
                if transcript:
                    # 1a. FAST PATH: câu đơn giản (chào hỏi, phép tính) trả lời ngay,
                    #     bỏ qua Gemini -> nhanh hơn nhiều & không tốn quota API.
                    local = try_local_answer(transcript)
                    if local:
                        answer, emotion, action = local
                        logger.info(f"⚡ Trả lời nhanh (local, không gọi Gemini): {answer}")
                    else:
                        answer, emotion, action = await call_gemini(transcript)
            except Exception as ge:
                logger.warning(f"Groq STT lỗi ({ge}), chuyển sang dùng Gemini Multimodal Audio...")

        # 2. Nếu không có Groq Key hoặc Groq lỗi -> Dùng Gemini Multimodal Audio trực tiếp!
        if not answer:
            transcript, answer, emotion, action = await call_gemini_multimodal_audio(audio_bytes)

        logger.info(f"🤖 AI: {answer} | emotion={emotion} | action={action}")

        # KHÔNG tạo gTTS ở đây: ESP32 (không có PSRAM) bỏ qua audio_base64 và
        # gọi /tts riêng để lấy MP3. Bỏ gTTS thừa giúp phản hồi nhanh hơn ~1.3s/lượt.
        return RobotResponse(
            version=1,
            transcript=transcript,
            answer=answer,
            emotion=emotion,
            action=action,
            audio_format="none",
            audio_base64="",
        )

    except Exception as e:
        logger.error(f"Lỗi /ask-audio: {e}")
        raise HTTPException(status_code=500, detail=str(e))


@app.get("/tts")
async def tts(text: str):
    """Trả về MP3 THÔ cho ESP32 phát loa trực tiếp.

    ESP32-S3 trên board ES3C28P không có PSRAM nên không thể nhận
    audio_base64 (~100KB) trong JSON. Firmware gọi endpoint này riêng
    sau khi nhận câu trả lời, tải MP3 thẳng vào buffer và phát.
    """
    try:
        mp3_bytes = call_gtts(text)
        return Response(content=mp3_bytes, media_type="audio/mpeg")
    except Exception as e:
        logger.error(f"Lỗi /tts: {e}")
        raise HTTPException(status_code=500, detail=str(e))
