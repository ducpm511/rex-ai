"""
Bộ não local (rule-based fast path) cho Rex AI.

Trả lời NGAY các câu đơn giản (chào hỏi, phép tính, câu hỏi cố định) mà
KHÔNG cần gọi Gemini — giảm độ trễ đáng kể và tiết kiệm quota API.

Cách dùng:
    from local_brain import try_local_answer
    result = try_local_answer(transcript)   # -> (answer, emotion, action) hoặc None
    if result is None:
        # câu phức tạp -> gọi Gemini như bình thường

Emotion hợp lệ: neutral | happy | thinking | surprised | sad
Action hợp lệ : none | wave_left | wave_right | wave_both | raise_both | clap | shrug
"""

import re

# ------------------------------------------------------------
# Số đếm tiếng Việt -> số nguyên (hỗ trợ 0..999, đủ cho toán cấp 1)
# ------------------------------------------------------------
_UNITS = {
    "không": 0, "một": 1, "mốt": 1, "hai": 2, "ba": 3, "bốn": 4, "tư": 4,
    "năm": 5, "lăm": 5, "nhăm": 5, "sáu": 6, "bảy": 7, "bẩy": 7,
    "tám": 8, "chín": 9,
}
_NUMBER_TOKENS = set(_UNITS) | {"mười", "mươi", "trăm", "linh", "lẻ"}

# Từ dừng ở đuôi câu hỏi ("... bằng mấy?", "... là bao nhiêu?")
_STOP = {
    "bằng", "mấy", "bao", "nhiêu", "là", "rồi", "nhỉ", "vậy", "ạ",
    "thì", "sao", "kết", "quả", "ra", "nào", "cho", "biết", "hỏi",
    "ơi", "rex", "này", "đó",
}


def _norm(text: str) -> str:
    """Chuẩn hóa: bỏ dấu câu, viết thường, gộp khoảng trắng."""
    text = re.sub(r"[^\w\s]", " ", text.lower())
    return re.sub(r"\s+", " ", text).strip()


def _vn_words_to_int(words):
    """Chuyển danh sách từ số tiếng Việt thành số nguyên (0..999) hoặc None."""
    if not words:
        return None
    hundreds = 0
    if "trăm" in words:
        i = words.index("trăm")
        left = words[:i]
        h = _UNITS.get(left[0]) if left else 1
        if h is None:
            return None
        hundreds = h * 100
        words = [w for w in words[i + 1:] if w not in ("linh", "lẻ")]

    tens = units = 0
    if "mười" in words:                       # 10..19: "mười", "mười hai"
        i = words.index("mười")
        tens = 10
        rest = words[i + 1:]
        if rest:
            u = _UNITS.get(rest[0])
            if u is None:
                return None
            units = u
    elif "mươi" in words:                      # 20..99: "hai mươi", "hai mươi ba"
        i = words.index("mươi")
        if i == 0:
            return None
        t = _UNITS.get(words[i - 1])
        if t is None:
            return None
        tens = t * 10
        rest = words[i + 1:]
        if rest:
            u = _UNITS.get(rest[0])
            if u is None:
                return None
            units = u
    elif words:                                # số đơn 0..9
        u = _UNITS.get(words[0])
        if u is None:
            return None
        units = u

    return hundreds + tens + units


def _parse_number(tokens):
    """Đọc 1 con số từ danh sách token (dạng chữ số '12' hoặc chữ 'mười hai')."""
    tokens = [t for t in tokens if t not in _STOP]
    if not tokens:
        return None
    if len(tokens) == 1 and tokens[0].isdigit():
        return int(tokens[0])
    if all(t in _NUMBER_TOKENS for t in tokens):
        return _vn_words_to_int(tokens)
    digits = [t for t in tokens if t.isdigit()]
    if len(digits) == 1:
        return int(digits[0])
    return None


# Toán tử: từ khóa / ký hiệu -> (ký hiệu, chữ đọc)
_OPS = [
    ({"cộng", "+"},        "+", "cộng"),
    ({"trừ", "-"},         "-", "trừ"),
    ({"nhân", "x", "*"},   "*", "nhân"),
    ({"chia", "/", "÷"},   "/", "chia"),
]


def _solve_math(text: str):
    """Giải phép tính 2 số nếu câu có đúng 1 toán tử. Trả (answer, emotion, action) hoặc None."""
    tokens = _norm(text).split()

    op_idx = op_sym = op_word = None
    for idx, tok in enumerate(tokens):
        for keys, sym, word in _OPS:
            if tok in keys:
                if op_idx is not None:
                    return None  # >1 toán tử -> để Gemini xử lý
                op_idx, op_sym, op_word = idx, sym, word
    if op_idx is None:
        return None

    a = _parse_number(tokens[:op_idx])
    b = _parse_number(tokens[op_idx + 1:])
    if a is None or b is None:
        return None

    if op_sym == "+":
        r = a + b
    elif op_sym == "-":
        r = a - b
    elif op_sym == "*":
        r = a * b
    else:
        if b == 0:
            return ("Ối, không thể chia cho 0 được đâu nhé!", "surprised", "none")
        val = a / b
        r = int(val) if val == int(val) else round(val, 2)

    r_str = str(r).replace(".", ",")  # dấu thập phân kiểu Việt
    return (f"{a} {op_word} {b} bằng {r_str}. Em giỏi quá!", "happy", "clap")


# ------------------------------------------------------------
# Lệnh điều khiển + câu hỏi/lời chào cố định — khớp theo từ khóa
# (kiểm tra SAU phép tính). Mỗi rule: (từ khóa, answer, emotion, action)
# LƯU Ý thứ tự: rule khớp trước sẽ thắng, nên đặt lệnh cụ thể lên trên.
# ------------------------------------------------------------
_RULES = [
    # --- CÁC HÀNH ĐỘNG ĐẶC BIỆT MỚI THÊM ---
    # 1. Tập thể dục (hãy vận động, hãy tập thể dục, hướng dẫn tập thể dục, thể thao, khuyên khi mệt mỏi)
    (["hãy vận động", "hãy tập thể dục", "hướng dẫn tập thể dục", "thể thao",
      "làm gì khi mệt mỏi", "lời khuyên khi mệt mỏi"],
     "Hãy làm theo mình nhé", "happy", "exercise"),

    # 2. Cỗ vũ / Năng động (yêu cầu cỗ vũ, cỗ vũ đi, làm vẻ năng động)
    (["năng động","làm vẻ năng động", "thể hiện năng động", "cỗ vũ cho mình đi", "yêu cầu cổ vũ",
      "cỗ vũ đi", "cổ vũ đi", "cỗ vũ", "cổ vũ"],
     " ", "excited", "cheer"),

    # 3. Làm nũng / Bị chọc ghẹo (hãy làm nũng, làm nũng đi, làm nũng, bị chọc ghẹo, trêu chọc)
    (["bị chọc ghẹo", "chọc ghẹo", "hãy làm nũng", "làm nũng đi", "làm nũng", "nhõng nhẽo", "bị trêu chọc", "hãy nhõng nhẽo"],
     " ", "love", "cute"),

    # 4. Bắt chước chim cánh cụt (bắt chước chim cánh cụt, bắt chước dáng đi chim cánh cụt, cánh cụt)
    (["bắt chước chim cánh cụt", "bắt chước dáng đi chim cánh cụt", "cánh cụt"],
     " ", "surprised", "penguin"),

    # 5. Nhảy theo trend (nhảy, đú trend, nhảy theo trend)
    (["nhảy theo trend", "nhẩy theo trend", "nhay theo trend", "đú trend", "du trend",
      "nhảy đi", "nhẩy đi", "nhay di", "nhảy", "nhẩy", "nhay", "nhảy múa", "nhẩy múa", "múa đi"],
     "Rex nhảy theo trend đây, cùng xem nhé!", "excited", "dance"),

    # --- LỆNH ĐIỀU KHIỂN ---
    (["phát nhạc", "mở nhạc", "bật nhạc", "nghe nhạc", "chơi nhạc",
      "mở bài hát", "phát bài hát", "cho nghe nhạc"],
     "Rex bật nhạc đây, cùng nghe nhé!", "excited", "play_music"),
    (["vẫy tay", "vẩy tay", "chào bằng tay", "vẫy chào"],
     "Rex vẫy tay chào bạn nè!", "happy", "wave_both"),
    (["vỗ tay", "hoan hô"],
     "Hoan hô! Giỏi lắm!", "happy", "clap"),

    # --- LỆNH BIỂU CẢM ---
    (["thả tim", "yêu thương", "mắt trái tim", "làm mặt yêu", "dễ thương"],
     "Rex thương bạn nhiều lắm nè!", "love", "raise_both"),
    (["mệt quá", "mệt rồi", "buồn ngủ", "làm mặt mệt", "mỏi mệt", "chán quá"],
     "Rex hơi mệt xíu, nghỉ chút nhé...", "tired", "none"),
    (["hào hứng", "phấn khích", "phấn khởi"],
     "Wow, Rex hào hứng quá đi!", "excited", "raise_both"),
    (["tức giận", "giận dữ", "nổi giận", "làm mặt giận", "mặt giận", "cáu kỉnh"],
     "Grrr, Rex đang giận đây!", "angry", "shrug"),
    (["vui lên", "cười lên", "làm mặt vui", "vui vẻ lên", "hãy vui", "mặt vui"],
     "Yay, Rex vui lắm nè!", "happy", "clap"),
    (["buồn nào", "làm mặt buồn", "giả vờ buồn", "tỏ ra buồn", "mặt buồn", "buồn đi"],
     "Hức, Rex thấy buồn ghê...", "sad", "none"),

    # --- CHÀO HỎI / HỎI ĐÁP CỐ ĐỊNH ---
    (["tạm biệt bạn", "chào bạn tôi đi đây", "tôi đi về nhé", "chào tạm biệt", "tạm biệt", "bye bye", "bye", "gặp lại"],
     "Tạm biệt bạn nhé, hẹn gặp lại!", "happy", "wave_hello"),
    (["xin chào", "chào bạn", "chào rex", "hello", "hi", "a lô", "alo"],
     "Xin chào bạn! Rất vui được gặp bạn.", "happy", "wave_hello"),
    (["tên gì", "tên là gì", "bạn là ai", "mày là ai", "giới thiệu"],
     "Mình là Rex, robot học tập thân thiện của bạn!", "happy", "raise_both"),
    (["khỏe không", "có khỏe", "thế nào rồi", "ổn không"],
     "Mình khỏe lắm, cảm ơn bạn đã hỏi thăm!", "happy", "none"),
    (["cảm ơn", "cám ơn", "thank"],
     "Không có gì đâu, mình luôn sẵn lòng giúp bạn!", "happy", "none"),
    (["ai tạo ra bạn", "ai làm ra bạn", "ai chế tạo"],
     "Mình được các bạn ở CodeSpace tạo ra đấy!", "happy", "none"),
]


def _match_rules(text: str):
    # Khớp theo TỪ NGUYÊN VẸN (chuỗi từ liên tiếp), KHÔNG phải chuỗi con.
    # Tránh lỗi: từ khóa ngắn như "hi" lọt vào giữa chữ "nhiêu", "alo" vào "..."
    tokens = _norm(text).split()
    for keywords, answer, emotion, action in _RULES:
        for kw in keywords:
            kw_tokens = _norm(kw).split()
            m = len(kw_tokens)
            if m == 0:
                continue
            for i in range(len(tokens) - m + 1):
                if tokens[i:i + m] == kw_tokens:
                    return (answer, emotion, action)
    return None


def try_local_answer(transcript: str):
    """Thử trả lời nhanh không cần Gemini.
    Trả về (answer, emotion, action) nếu khớp, ngược lại None."""
    if not transcript or not transcript.strip():
        return None
    return _solve_math(transcript) or _match_rules(transcript)
