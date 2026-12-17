import { SKELETON } from './BodyTracker.mjs';

const COLORS = ['#22d3ee', '#f472b6']; // P1 cyan, P2 pink

export class PoseRenderer {
  constructor(canvas, video) {
    this.canvas = canvas;
    this.video  = video;
    this.ctx = canvas.getContext('2d');
    this._rect = { sx: 0, sy: 0, sw: 1, sh: 1 };
    this.resize();
    window.addEventListener('resize', () => this.resize());
    window.addEventListener('orientationchange', () => this.resize());
    window.visualViewport?.addEventListener('resize', () => this.resize());
  }

  resize() {
    const dpr = devicePixelRatio || 1;
    const cssW = this.canvas.clientWidth;
    const cssH = this.canvas.clientHeight;
    this.canvas.width  = cssW * dpr;
    this.canvas.height = cssH * dpr;
    this.ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    this._updateCoverRect(cssW, cssH);
  }

  _updateCoverRect(cssW, cssH) {
    const vw = this.video.videoWidth  || 1;
    const vh = this.video.videoHeight || 1;
    const scale = Math.max(cssW / vw, cssH / vh);
    const displayedW = vw * scale;
    const displayedH = vh * scale;
    const offsetX = (cssW - displayedW) / 2;
    const offsetY = (cssH - displayedH) / 2;
    this._rect = { sx: offsetX, sy: offsetY, sw: displayedW, sh: displayedH };
  }

  _map(kx, ky) {
    const r = this._rect;
    return [ r.sx + kx * r.sw, r.sy + ky * r.sh ];
  }

  draw(players) {
    const ctx = this.ctx;
    const cssW = this.canvas.clientWidth;
    const cssH = this.canvas.clientHeight;
    ctx.clearRect(0, 0, cssW, cssH);

    this._updateCoverRect(cssW, cssH);

    players.forEach((p, i) => {
      if (!p) return;
      const color = COLORS[i];
      const lms = p.landmarks;

      ctx.strokeStyle = color;
      ctx.lineWidth = 4;
      ctx.lineCap = 'round';
      for (const [a, b] of SKELETON) {
        const la = lms[a], lb = lms[b];
        if (la.visibility < 0.3 || lb.visibility < 0.3) continue;
        const [x1, y1] = this._map(la.x, la.y);
        const [x2, y2] = this._map(lb.x, lb.y);
        ctx.beginPath();
        ctx.moveTo(x1, y1);
        ctx.lineTo(x2, y2);
        ctx.stroke();
      }

      ctx.fillStyle = color;
      for (const l of lms) {
        if (l.visibility < 0.3) continue;
        const [x, y] = this._map(l.x, l.y);
        ctx.beginPath();
        ctx.arc(x, y, 5, 0, Math.PI * 2);
        ctx.fill();
      }

      const [cx, cy] = this._map(p.center[0], p.center[1]);
      ctx.fillStyle = '#fff';
      ctx.font = 'bold 14px system-ui';
      ctx.fillText(`P${i + 1}`, cx - 10, cy - 20);
    });
  }
}