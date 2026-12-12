import { utterances, transcribe, speechOrder } from "./speech.js";
import { stopCamera } from "./camera.js";

const $ = (id) => document.getElementById(id);
const button = $("voice"),
  status = $("voiceStatus"),
  heard = $("heard"),
  tip = $("tip");
const help = tip.textContent;
let session;
const warm=()=>transcribe(new Int16Array(0)).catch(()=>{});

// `hear` gets sentences outside the driving commands, for Nova to handle.
export function microphone(dispatch, disconnected, hear = () => false, first = () => false) {
  let hushed = 0;
  function end(message = "") {
    const s = session;
    session = null;
    if (s) {
      clearTimeout(s.timeout);
      s.stream?.getTracks().forEach((t) => t.stop());
      s.node?.disconnect();
      s.controller.abort();
      s.context?.close();
    }
    $("camera").disabled = false;
    button.querySelector("span").textContent = "Voice";
    button.setAttribute("aria-pressed", "false");
    tip.textContent = help;
    $("voiceReadout").hidden = !message;
    status.textContent = message;
    heard.textContent = "";
    $("level").style.width = "0%";
    if (s?.assistant) s.assistant.done(s.text, message);

  }
  async function begin(assistant) {
    stopCamera();
    const s = (session = { assistant, controller:new AbortController() });
    warm();
    assistant?.status("Starting…");
    $("camera").disabled = true;
    button.setAttribute("aria-pressed", "true");
    button.querySelector("span").textContent = "Mic off";
    $("voiceReadout").hidden = false;
    heard.textContent = "Audio stays on this device";
    status.textContent = "Allow microphone access";
    try {
      const ctx = (s.context = new AudioContext());
      await ctx.resume();
      if (session !== s) return;
      const stream = await navigator.mediaDevices.getUserMedia({
        audio: {
          channelCount: 1,
          echoCancellation: true,
          noiseSuppression: true,
          autoGainControl: true,
        },
        video: false,
      });
      if (session !== s) {
        stream.getTracks().forEach((t) => t.stop());
        return;
      }
      s.stream = stream;
      function lost() {
        if (session !== s) return;
        end("Microphone lost · retry");
        disconnected();
      }
      stream.getAudioTracks()[0].onended = lost;
      status.textContent = "Starting Whisper…";
      await ctx.audioWorklet.addModule("/voice-input.js");
      if (session !== s) return;
      const node = (s.node = new AudioWorkletNode(ctx, "voice-input"));
      node.onprocessorerror = lost;
      const filter = ctx.createBiquadFilter();
      filter.type = "highpass";
      filter.frequency.value = 90;
      let chain = ctx.createMediaStreamSource(stream).connect(filter);
      for (const q of [0.54, 1.31]) {
        const low = ctx.createBiquadFilter();
        low.type = "lowpass";
        low.frequency.value = 7000;
        low.Q.value = 20 * Math.log10(q);
        chain = chain.connect(low);
      }
      chain.connect(node);
      node.connect(ctx.destination);
      let pending=0,received=0,processing=Promise.resolve(),recording=false;
      function progress(message){
        status.textContent=message;
        assistant?.status(message);
      }
      function fail(){
        if(session===s)end("Whisper unavailable · check local server");
      }
      const gate=utterances(pcm=>{
        recording=false;
        if(session!==s || (assistant&&pending))return;
        if(pending>=2){heard.textContent="Busy · repeat that command";return}
        pending++;
        clearTimeout(s.timeout);
        progress("Transcribing…");
        processing=processing.then(async()=>{
          if(session!==s)return;
          const text=await transcribe(pcm,!!assistant,s.controller.signal);
          if(session!==s)return;
          pending--;
          if(assistant){
            s.text=text;
            end(text?"":"No clear speech. Tap to retry.");
          }else{
            if(!pending&&!recording)progress("Whisper · Listening");
            const order=speechOrder(text);
            heard.textContent=text||"No clear speech · Say it again";
            // An officer at the window gets the answer before the car does.
            if(text&&first(text));
            else if(order?.mode==="Off")end();
            else if(order)dispatch(order);
            else if(text&&!hear(text))heard.textContent=text+" · Say it another way";
          }
        }).catch(fail);
      },!!assistant,()=>{
        recording=true;
        progress("Hearing you…");
        clearTimeout(s.timeout);s.timeout=null;
      });
      s.recognizer=gate;
      s.finish=()=>{if(recording)gate.finish();if(!pending)end()};
      progress("Starting mic…");
      if(assistant)s.timeout=setTimeout(()=>{if(session===s)end("No speech heard. Tap to retry.")},16000);
      node.port.onmessage=({data})=>{
        if(session!==s || (assistant&&pending))return;
        if(performance.now()<hushed){$("level").style.width="0%";return}
        if(++received===56&&!recording&&!pending)progress(assistant?"Listening…":"Whisper · Listening");
        gate.feed(data);
        if(assistant&&!recording&&!pending&&!s.timeout)s.timeout=setTimeout(()=>{if(session===s)end("Tap to retry.")},14000);
        let peak=0;
        for(const v of data)peak=Math.max(peak,Math.abs(v));
        $("level").style.width=Math.min(100,peak*350)+"%";
      };
      heard.textContent=assistant?"Ask Nova a question":"Say “take me to the marina”";
      tip.textContent="Local Whisper · Pause between requests";
    } catch (e) {
      console.error(e);
      if (session === s)
        end(
          e.name === "NotAllowedError"
            ? "Mic blocked · allow access and retry"
            : s.stream
              ? "Speech model unavailable · retry"
              : "Mic unavailable · check your input",
        );
    }
  }
  button.onpointerenter = warm;
  button.onclick = () => (session ? end() : begin());
  addEventListener("pagehide", () => end());
  return {
    assistant(status, done) {
      if (session) end();
      begin({ status, done });
    },
    finishAssistant(){if(session?.assistant)session.finish?session.finish():end()},
    cancelAssistant() {
      if (session?.assistant) end();
    },
    active: () => !!session?.recognizer,
    // Ignore the microphone while Nova talks, so she never answers herself.
    hush(ms) {
      hushed = performance.now() + ms;
    },
    feedback: (label) => {
      if (session && status.textContent !== label) status.textContent = label;
    },
  };
}
