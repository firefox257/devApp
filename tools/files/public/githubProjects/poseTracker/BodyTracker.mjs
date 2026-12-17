// Two-player body tracker using MediaPipe PoseLandmarker (multi-pose).
// Works on iPhone Safari. Emits normalized (0..1) keypoints per player.

import { FilesetResolver, PoseLandmarker } from
  'https://cdn.jsdelivr.net/npm/@mediapipe/tasks-vision@0.10.14/vision_bundle.mjs';

export const LANDMARK_NAMES = [
  'nose','left_eye_inner','left_eye','left_eye_outer',
  'right_eye_inner','right_eye','right_eye_outer',
  'left_ear','right_ear',
  'mouth_left','mouth_right',
  'left_shoulder','right_shoulder',
  'left_elbow','right_elbow',
  'left_wrist','right_wrist',
  'left_pinky','right_pinky','left_index','right_index',
  'left_thumb','right_thumb',
  'left_hip','right_hip',
  'left_knee','right_knee',
  'left_ankle','right_ankle',
  'left_heel','right_heel',
  'left_foot_index','right_foot_index'
];

export const SKELETON = [
  [11,12],[11,13],[13,15],[12,14],[14,16],
  [11,23],[12,24],[23,24],
  [23,25],[25,27],[24,26],[26,28],
  [0,1],[1,2],[2,3],[3,7],[0,4],[4,5],[5,6],[6,8]
];

export class BodyTracker {
  constructor(opts = {}) {
    this.video        = opts.video;
    this.maxPoses     = opts.maxPoses ?? 2;
    this.minDetection = opts.minDetectionConfidence ?? 0.3;
    this.minPresence  = opts.minPosePresenceConfidence ?? 0.3;
    this.minTracking  = opts.minTrackingConfidence ?? 0.3;
    this.smoothing    = opts.smoothing ?? 0.55;
    this.onPose       = opts.onPose ?? null;
    this.onStatus     = opts.onStatus ?? null;
    this.onDebug      = opts.onDebug ?? null;

    this.landmarker = null;
    this.running = false;
    this.prevPlayers = [null, null];
    this._raf = 0;
    this._frameCount = 0;
    this._lastError = null;
  }

  _status(msg, isErr = false) { this.onStatus?.(msg, isErr); }

  async init() {
    try {
      this._status('requesting camera…');
      const stream = await navigator.mediaDevices.getUserMedia({
        video: { facingMode: 'user', width: { ideal: 640 }, height: { ideal: 480 } },
        audio: false
      });
      this.video.srcObject = stream;
      await this.video.play();

      await new Promise((resolve, reject) => {
        const check = () => {
          if (this.video.readyState >= 3) resolve();
          else setTimeout(check, 50);
        };
        this.video.onloadeddata = check;
        check();
        setTimeout(() => reject(new Error('video never produced a frame')), 8000);
      });
      this._status(`camera ok (${this.video.videoWidth}×${this.video.videoHeight})`);

      this._status('loading pose model (lite)…');
      const vision = await FilesetResolver.forVisionTasks(
        'https://cdn.jsdelivr.net/npm/@mediapipe/tasks-vision@0.10.14/wasm'
      );
      this.landmarker = await PoseLandmarker.createFromOptions(vision, {
        baseOptions: {
          modelAssetPath:
            'https://storage.googleapis.com/mediapipe-models/pose_landmarker/pose_landmarker_lite/float16/1/pose_landmarker_lite.task',
          delegate: 'GPU'
        },
        runningMode: 'VIDEO',
        numPoses: this.maxPoses,
        minPoseDetectionConfidence: this.minDetection,
        minPosePresenceConfidence: this.minPresence,
        minTrackingConfidence: this.minTracking
      });
      this._status('model ready');
    } catch (e) {
      this._status('init error: ' + (e.message || e), true);
      throw e;
    }
  }

  start() {
    if (this.running) return;
    this.running = true;
    this._loop();
  }

  stop() {
    this.running = false;
    cancelAnimationFrame(this._raf);
    const s = this.video?.srcObject;
    if (s) s.getTracks().forEach(t => t.stop());
    this.landmarker?.close();
  }

  _loop() {
    if (!this.running) return;
    const t0 = performance.now();
    this._frameCount++;

    let result = null;
    try {
      result = this.landmarker.detectForVideo(this.video, performance.now());
    } catch (e) {
      this._lastError = e.message || String(e);
    }

    const rawPoses = result?.landmarks || [];
    const players = this._assign(rawPoses);
    const dt = performance.now() - t0;

    this.onDebug?.({
      frame: this._frameCount,
      rawPoses: rawPoses.length,
      players: players.map(p => p ? '✓' : '—').join(''),
      dt: dt.toFixed(1),
      error: this._lastError
    });

    if (this.onPose) this.onPose(players, dt);
    this._raf = requestAnimationFrame(() => this._loop());
  }

  _assign(poses) {
    const out = [null, null];
    const used = [false, false];

    const sorted = poses
      .map(p => {
        const cx = p.reduce((s, l) => s + l.x, 0) / p.length;
        return { landmarks: p, cx };
      })
      .sort((a, b) => a.cx - b.cx);

    for (const p of sorted) {
      let slot = p.cx < 0.5 ? 0 : 1;
      if (used[slot]) slot = slot === 0 ? 1 : 0;
      if (used[slot]) continue;
      out[slot] = this._smooth(p.landmarks, slot);
      used[slot] = true;
    }
    this.prevPlayers = out;
    return out;
  }

  _smooth(landmarks, slot) {
    const prev = this.prevPlayers[slot];
    if (!prev) return { landmarks, center: this._center(landmarks) };
    const a = this.smoothing;
    const smoothed = landmarks.map((l, i) => {
      const p = prev.landmarks[i];
      const ok = l.visibility > 0.3 && p.visibility > 0.3;
      return {
        x: ok ? a * p.x + (1 - a) * l.x : l.x,
        y: ok ? a * p.y + (1 - a) * l.y : l.y,
        z: l.z,
        visibility: l.visibility
      };
    });
    return { landmarks: smoothed, center: this._center(smoothed) };
  }

  _center(lms) {
    let x = 0, y = 0, n = 0;
    for (const l of lms) if (l.visibility > 0.2) { x += l.x; y += l.y; n++; }
    return n ? [x / n, y / n] : [0.5, 0.5];
  }
}