import { Driver, measure, RightHand } from "./gesture";
const $ = (id) => document.getElementById(id);
const video = $("video"),
  view = $("view"),
  ctx = view.getContext("2d"),
  driver = new Driver();
let tracker = new RightHand();
let stream,
  model,
  prev,
  lastFrame = 0,
  latest = 0;
const button = $("camera"),
  info = $("info");
const label = "Camera";
function stop(msg = "") {
  stream?.getTracks().forEach((t) => t.stop());
  stream = null;
  video.srcObject = null;
  button.querySelector("span").textContent = label;
  view.hidden = true;
  tracker = new RightHand();
  driver.reset();
  info.textContent = msg;
}
export function resetHand() {
  tracker = new RightHand();
  driver.reset();
}
export function hand(now) {
  if (!stream || !model) return "Coast";
  if (
    video.readyState >= 2 &&
    video.currentTime !== prev &&
    now - lastFrame > 42
  ) {
    prev = video.currentTime;
    lastFrame = now;
    try {
      ctx.save();
      ctx.translate(view.width, 0);
      ctx.scale(-1, 1);
      ctx.drawImage(video, 0, 0, view.width, view.height);
      ctx.restore();
      const result = model.detectForVideo(view, now);
      // Input is mirrored to match MediaPipe's selfie handedness convention.
      const i = tracker.select(result, now);
      if (i >= 0) {
        latest = now;
        const p = result.landmarks[i];
        const { pose, size } = measure(
          p,
          view.width / view.height,
          result.worldLandmarks?.[i],
        );
        driver.sample({ pose, size }, now);
        ctx.fillStyle = "#cfff46";
        for (const point of p)
          ctx.fillRect(
            point.x * view.width - 3,
            point.y * view.height - 3,
            6,
            6,
          );
        info.textContent = driver.pose + " / " + driver.action;
      } else if (now - latest > 260) {
        info.textContent = "Show your right hand";
      }
    } catch (e) {
      console.error(e);
      stop("Tracking error • try again");
    }
  }
  return driver.output(now);
}
async function load() {
  const { FilesetResolver, HandLandmarker } =
    await import("@mediapipe/tasks-vision");
  return HandLandmarker.createFromOptions(
    await FilesetResolver.forVisionTasks("/wasm"),
    {
      baseOptions: { modelAssetPath: "/hand.task" },
      runningMode: "VIDEO",
      numHands: 2,
      minDetectionConfidence: 0.42,
      minHandPresenceConfidence: 0.42,
      minTrackingConfidence: 0.45,
    },
  );
}
button.onclick = async () => {
  if (stream) {
    stop();
    return;
  }
  button.disabled = true;
  $("voice").disabled = true;
  try {
    info.textContent = "Loading hand tracker…";
    model ||= await load();
    info.textContent = "Allow camera access";
    stream = await navigator.mediaDevices.getUserMedia({
      video: { facingMode: "user", width: 640, height: 480 },
      audio: false,
    });
    video.srcObject = stream;
    await video.play();
    view.width = 640;
    view.height = Math.round((640 * video.videoHeight) / video.videoWidth);
    view.hidden = false;
    button.querySelector("span").textContent = "Stop camera";
    stream.getVideoTracks()[0].onended = () => stop("Camera disconnected");
  } catch (e) {
    console.error(e);
    stop(
      !model
        ? "Tracker failed to load"
        : e.name === "NotAllowedError"
          ? "Camera blocked • check permissions"
          : "Camera unavailable • try Chrome or Edge",
    );
  } finally {
    button.disabled = false;
    $("voice").disabled = false;
  }
};
addEventListener("pagehide", () => stop());
export function stopCamera() {
  stop();
}
