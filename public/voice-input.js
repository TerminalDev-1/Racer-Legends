// Resample the microphone to 16 kHz mono and send it in 20 ms blocks. Doing it
// here works at any hardware rate; some browsers refuse to connect a 48 kHz
// microphone to a 16 kHz audio graph. The graph removes everything above
// 7 kHz first, so interpolation cannot fold noise back into speech.
class VoiceInput extends AudioWorkletProcessor {
  constructor() {
    super();
    this.samples = new Float32Array(320);
    this.offset = 0;
    this.step = sampleRate / 16000;
    this.at = 0;
    this.previous = 0;
  }
  process(inputs) {
    const channel = inputs[0]?.[0];
    if (channel)
      for (const v of channel) {
        // `at` is the distance in input samples to the next output sample.
        while (this.at <= 1) {
          this.samples[this.offset++] =
            this.previous + (v - this.previous) * this.at;
          this.at += this.step;
          if (this.offset === this.samples.length) {
            this.port.postMessage(this.samples);
            this.offset = 0;
          }
        }
        this.at -= 1;
        this.previous = v;
      }
    return true;
  }
}
registerProcessor("voice-input", VoiceInput);
