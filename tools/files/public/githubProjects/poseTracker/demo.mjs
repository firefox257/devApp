import { BodyTracker } from './BodyTracker.mjs';
import { PoseRenderer } from './PoseRenderer.mjs';

const video    = document.getElementById('cam');
const canvas   = document.getElementById('overlay');
const hud      = document.getElementById('hud');
const startEl  = document.getElementById('start');
const startBtn = document.getElementById('startBtn');

const renderer = new PoseRenderer(canvas, video);

const tracker = new BodyTracker({
  video,
  maxPoses: 2,
  minDetectionConfidence: 0.3,
  minPosePresenceConfidence: 0.3,
  minTrackingConfidence: 0.3,
  smoothing: 0.55,
  onPose(players, dtMs) {
    renderer.draw(players);
  },
  onStatus(msg, isErr) {
    hud.textContent = msg;
    hud.classList.toggle('err', !!isErr);
  },
  onDebug(d) {
    hud.textContent =
      `frame ${d.frame}  poses ${d.rawPoses}  P:${d.players}  ${d.dt}ms` +
      (d.error ? `\nERR: ${d.error}` : '');
  }
});

startBtn.addEventListener('click', async () => {
  startEl.style.display = 'none';
  try {
    await tracker.init();
    tracker.start();
  } catch (e) {
    startEl.style.display = 'flex';
    startBtn.textContent = 'Retry';
    console.error(e);
  }
});