"""Resident CPU-only Whisper worker. PCM enters through stdin and stays in memory."""
import base64
import json
import sys

import numpy as np
from faster_whisper import WhisperModel

model = WhisperModel("base.en", compute_type="int8", device="cpu", cpu_threads=4,
                     local_files_only=True)
print(json.dumps({"ready": True}), flush=True)


def recognize(request):
    pcm = np.frombuffer(base64.b64decode(request["pcm"]), dtype="<i2")
    audio = pcm.astype(np.float32) / 32768
    peak = float(np.max(np.abs(audio)))
    if peak < .005 or np.sqrt(np.mean(audio**2)) < .0012:
        return ""
    audio *= min(.86 / peak, 8)
    prompt = ("Pacific Coast. Drive to the marina. Get out. Turn left. Boost. "
              "Accelerate immediately. Walk fifty steps. Make it rain. Open phone. Get in. Stop.")
    if request["assistant"]:
        prompt = "Nova, Pacific Coast. Help with driving, jobs, weather, maps and directions."
    segments, _ = model.transcribe(
        audio, language="en", beam_size=2, temperature=0, initial_prompt=prompt,
        condition_on_previous_text=False, without_timestamps=True, max_new_tokens=110,
    )
    words = [s.text.strip() for s in segments
             if s.no_speech_prob < .65 and s.avg_logprob > -.95 and s.compression_ratio < 2.3]
    text = " ".join(words)[:300]
    # Whisper fills near-silence with these sign-offs.
    if text.lower().strip(" .!") in {"you", "bye", "bye bye", "thank you", "thanks for watching"}:
        return ""
    return text


for line in sys.stdin:
    try:
        print(json.dumps({"text": recognize(json.loads(line))}), flush=True)
    except Exception as exc:
        print(json.dumps({"error": str(exc)[:200]}), flush=True)
