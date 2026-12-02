// 九尾狐桌宠 · 渲染层
// 角色美术 = assets/fox.png 原图（零重绘），仅做去底、分层与动效封装
(() => {
  const canvas = document.getElementById('stage');
  const ctx = canvas.getContext('2d');
  const bubbleEl = document.getElementById('bubble');
  const ringEl = document.getElementById('moodring');
  const ringValue = ringEl.querySelector('.value');
  const ringText = ringEl.querySelector('text');
  const menuEl = document.getElementById('menu');

  // 原图 198x278；左右各留 PADX 用于延展被画面裁断的尾尖，显示 0.95 倍
  const IMG_W = 198;
  const IMG_H = 278;
  const PADX = 12;
  const CW = IMG_W + PADX * 2;
  const S = 0.95;
  const OX = 44.5;
  const OY = 78;
  const PIVOT = { x: OX + (PADX + 99) * S, y: OY + 205 * S }; // 尾根枢轴（显示坐标）
  const MOUTH = { x: OX + (PADX + 99) * S, y: OY + 163 * S }; // 嘴部（显示坐标）
  const EYES = [
    { x: OX + (PADX + 85) * S, y: OY + 148 * S },
    { x: OX + (PADX + 113) * S, y: OY + 148 * S }
  ];
  const BASE = { x: 150, y: 332 }; // 全局变换基点（脚底）

  const LINES_PET = [
    '唔~ 主人的手最暖了…',
    '嘿嘿，再摸一下嘛！',
    '九尾被摸会蓬起来哦，知道吗？',
    '主人主人，今天也要一起修行吗？',
    '嗯…就是这里，舒服…',
    '闪闪闪——开心得冒光点了~',
    '别揉太用力，人家可是灵狐！',
    '主人的味道，记住啦~',
    '摇尾巴——九条一起摇！',
    '嘻嘻，收到主人的摸摸，能量满格！'
  ];
  const LINES_THANKS = [
    '灵果最甜了，谢谢主人！',
    '月华糕！感觉修为上涨~',
    '星尘脆脆的，最喜欢了！',
    '吃饱饱，尾巴都更亮啦！'
  ];
  const LINES_SIGH = [
    '唉…主人好久没理人家了…',
    '有点饿…有没有灵果呀？',
    '尾巴都不亮了，呜…'
  ];
  const FOOD_COLOR = { fruit: '#8FF3F8', cake: '#FFFFFF', dust: '#7FE7F0' };

  // ---------- 状态 ----------
  let mood = 80;
  let tailCanvas = null;
  let bodyCanvas = null;
  let furColor = '#E8FDFF';
  let ready = false;

  let down = false;
  let moved = false;
  let last = { x: 0, y: 0 };
  let dragging = false;

  let follow = { x: 0, y: 0, rot: 0 };
  let happyStart = -1e9;
  let chewStart = -1e9;
  let blinkUntil = 0;
  let nextBlink = 3000;
  let food = null; // {start, from, to, color}
  let sparkles = [];
  let dustReadyAt = 0;
  let bubbleTimer = null;

  const particles = [
    { x: 60, y: 110, p: 0 },
    { x: 244, y: 92, p: 1.3 },
    { x: 36, y: 210, p: 2.1 },
    { x: 262, y: 190, p: 3.4 },
    { x: 108, y: 60, p: 4.2 },
    { x: 208, y: 52, p: 5.1 }
  ];

  // ---------- 去底与分层 ----------
  function keyOut(img) {
    const c = document.createElement('canvas');
    c.width = CW;
    c.height = IMG_H;
    const g = c.getContext('2d', { willReadFrequently: true });
    // 原图居中，左右留白；把靠边的 8px 段横向拉伸进留白区，
    // 让被画面裁断的尾尖继续延伸，而不是出现一道切边
    g.drawImage(img, PADX, 0);
    g.drawImage(img, 0, 0, 8, IMG_H, 0, 0, PADX, IMG_H);
    g.drawImage(img, IMG_W - 8, 0, 8, IMG_H, PADX + IMG_W, 0, PADX, IMG_H);

    const data = g.getImageData(0, 0, CW, IMG_H);
    const d = data.data;
    // 加色光去底：alpha = max(r,g,b)
    for (let i = 0; i < d.length; i += 4) {
      const a = Math.max(d[i], d[i + 1], d[i + 2]);
      if (a === 0) {
        d[i + 3] = 0;
      } else {
        d[i] = Math.min(255, (d[i] * 255) / a);
        d[i + 1] = Math.min(255, (d[i + 1] * 255) / a);
        d[i + 2] = Math.min(255, (d[i + 2] * 255) / a);
        d[i + 3] = a;
      }
    }
    // 延伸区渐隐：越往外越透明，尾巴自然淡出
    for (let y = 0; y < IMG_H; y++) {
      for (let x = 0; x < CW; x++) {
        let k = 1;
        if (x < PADX) k = x / (PADX - 1);
        else if (x >= PADX + IMG_W) k = (CW - 1 - x) / (PADX - 1);
        if (k < 1) {
          const p = (y * CW + x) * 4 + 3;
          d[p] = Math.round(d[p] * Math.max(0, k));
        }
      }
    }
    // 身体周围光圈清零：以主体轮廓做距离场，仅在头+身外扩环带内，
    // 距轮廓 >2px 的环境光按远近压到全透明；尾巴区域不受影响
    const N = CW * IMG_H;
    const dist = new Int32Array(N).fill(9999);
    const queue = [];
    for (let p = 0; p < N; p++) {
      if (d[p * 4 + 3] >= 150) {
        dist[p] = 0;
        queue.push(p);
      }
    }
    for (let h = 0; h < queue.length; h++) {
      const p = queue[h];
      const px = p % CW;
      const py = (p / CW) | 0;
      const nd = dist[p] + 1;
      if (px > 0 && dist[p - 1] > nd) { dist[p - 1] = nd; queue.push(p - 1); }
      if (px < CW - 1 && dist[p + 1] > nd) { dist[p + 1] = nd; queue.push(p + 1); }
      if (py > 0 && dist[p - CW] > nd) { dist[p - CW] = nd; queue.push(p - CW); }
      if (py < IMG_H - 1 && dist[p + CW] > nd) { dist[p + CW] = nd; queue.push(p + CW); }
    }
    for (let y = 0; y < IMG_H; y++) {
      for (let x = 0; x < CW; x++) {
        if (!inMask(x, y, 20)) continue;
        const p = y * CW + x;
        const dd = dist[p];
        const f = dd <= 2 ? 1 : Math.max(0, 1 - (dd - 2) / 10);
        if (f < 1) d[p * 4 + 3] = Math.round(d[p * 4 + 3] * f);
      }
    }
    g.putImageData(data, 0, 0);
    return { canvas: c, ctx: g };
  }

  function inMask(x, y, pad) {
    // 入参为画布坐标，内部换算到原图坐标；头 + 身两椭圆并集，pad 为外扩像素
    x -= PADX;
    const head = ((x - 99) / (46 + pad)) ** 2 + ((y - 145) / (54 + pad)) ** 2 <= 1;
    const body = ((x - 99) / (52 + pad)) ** 2 + ((y - 214) / (54 + pad)) ** 2 <= 1;
    return head || body;
  }

  function buildLayers(keyed) {
    // 尾层 = 原图挖去遮罩；身层 = 原图仅保留遮罩
    // 两层共用同一遮罩边界（pad=2 的羽化过渡带），避免重叠区透明度叠加产生亮环
    tailCanvas = document.createElement('canvas');
    tailCanvas.width = CW;
    tailCanvas.height = IMG_H;
    const tg = tailCanvas.getContext('2d', { willReadFrequently: true });
    tg.drawImage(keyed.canvas, 0, 0);
    const td = tg.getImageData(0, 0, CW, IMG_H);
    for (let y = 0; y < IMG_H; y++) {
      for (let x = 0; x < CW; x++) {
        if (inMask(x, y, 2)) td.data[(y * CW + x) * 4 + 3] = 0;
      }
    }
    tg.putImageData(td, 0, 0);

    bodyCanvas = document.createElement('canvas');
    bodyCanvas.width = CW;
    bodyCanvas.height = IMG_H;
    const bg = bodyCanvas.getContext('2d', { willReadFrequently: true });
    bg.drawImage(keyed.canvas, 0, 0);
    const bd = bg.getImageData(0, 0, CW, IMG_H);
    for (let y = 0; y < IMG_H; y++) {
      for (let x = 0; x < CW; x++) {
        if (!inMask(x, y, 2)) bd.data[(y * CW + x) * 4 + 3] = 0;
      }
    }
    bg.putImageData(bd, 0, 0);

    // 眼皮贴片取样色（眼周毛色）
    const px = keyed.ctx.getImageData(PADX + 85, 136, 1, 1).data;
    furColor = `rgb(${px[0]},${px[1]},${px[2]})`;
  }

  function makeTrayIcon(keyed) {
    const c = document.createElement('canvas');
    c.width = 32;
    c.height = 32;
    const g = c.getContext('2d');
    g.drawImage(keyed.canvas, PADX, 0, IMG_W, IMG_H, 0, 0, 32, 32);
    window.api.setTrayIcon(c.toDataURL('image/png'));
  }

  // ---------- UI ----------
  function showBubble(text) {
    bubbleEl.textContent = text;
    bubbleEl.classList.remove('hide');
    bubbleEl.classList.add('show');
    clearTimeout(bubbleTimer);
    bubbleTimer = setTimeout(() => {
      bubbleEl.classList.remove('show');
      bubbleEl.classList.add('hide');
    }, 2500);
  }

  function updateRing() {
    const c = 87.96;
    ringValue.setAttribute('stroke-dasharray', `${(mood / 100) * c} ${c}`);
    ringText.textContent = String(Math.round(mood));
    ringEl.classList.toggle('low', mood < 30);
  }

  function saveMood() {
    window.api.saveState({ mood });
  }

  function addSparkles(x, y, n) {
    for (let i = 0; i < n; i++) {
      const a = Math.random() * Math.PI * 2;
      const v = 0.6 + Math.random() * 1.2;
      sparkles.push({
        x, y,
        vx: Math.cos(a) * v,
        vy: Math.sin(a) * v - 0.8,
        start: performance.now(),
        life: 700 + Math.random() * 400
      });
    }
  }

  function pet(t) {
    happyStart = t;
    addSparkles(150, 150, 6);
    showBubble(LINES_PET[(Math.random() * LINES_PET.length) | 0]);
  }

  // ---------- 喂食 ----------
  function feed(item, t) {
    const val = Number(item.dataset.val);
    const kind = item.dataset.food;
    const rect = menuEl.getBoundingClientRect();
    food = {
      start: t,
      from: { x: rect.left + 20, y: rect.top + 20 },
      to: { x: MOUTH.x, y: MOUTH.y },
      color: FOOD_COLOR[kind],
      val
    };
    if (kind === 'dust') dustReadyAt = Date.now() + 5 * 60 * 1000;
    closeMenu();
  }

  function openMenu(x, y) {
    menuEl.style.left = Math.min(x, 300 - 160) + 'px';
    menuEl.style.top = Math.min(y, 400 - 120) + 'px';
    menuEl.querySelectorAll('.item').forEach((el) => {
      el.classList.toggle('disabled', el.dataset.food === 'dust' && Date.now() < dustReadyAt);
    });
    menuEl.classList.add('open');
  }
  function closeMenu() {
    menuEl.classList.remove('open');
  }

  // ---------- 绘制 ----------
  function drawStar(x, y, r, alpha) {
    ctx.save();
    ctx.globalAlpha = alpha;
    ctx.strokeStyle = '#FFFFFF';
    ctx.lineWidth = 1.2;
    ctx.lineCap = 'round';
    ctx.beginPath();
    ctx.moveTo(x - r, y);
    ctx.lineTo(x + r, y);
    ctx.moveTo(x, y - r);
    ctx.lineTo(x, y + r);
    ctx.stroke();
    ctx.restore();
  }

  function frame(t) {
    ctx.clearRect(0, 0, 300, 400);
    if (!ready) {
      requestAnimationFrame(frame);
      return;
    }

    // 全局变换：呼吸 / 开心弹跳 / 咀嚼 / 拖拽拉伸 / 鼠标跟随
    const breath = 1 + 0.02 * (0.5 - 0.5 * Math.cos((t * Math.PI * 2) / 3600));
    let sy = breath;
    let happyP = (t - happyStart) / 1200;
    if (happyP >= 0 && happyP < 1) sy *= 1 + 0.08 * Math.sin(happyP * Math.PI * 3) * (1 - happyP);
    let chewP = (t - chewStart) / 900;
    if (chewP >= 0 && chewP < 1) sy *= 1 + 0.04 * Math.sin(chewP * Math.PI * 6) * (1 - chewP);
    if (dragging) sy *= 1.03;
    const sx = 1 + (1 - sy) * 0.6 - (dragging ? 0.03 : 0);

    ctx.save();
    ctx.translate(BASE.x + follow.x, BASE.y + follow.y);
    ctx.rotate(follow.rot);
    ctx.scale(sx, sy);
    ctx.translate(-BASE.x, -BASE.y);

    if (mood < 30) ctx.filter = 'saturate(0.55) brightness(0.9)';

    // 尾层微旋（九尾摆动）
    const tailRot = (1.2 * Math.PI / 180) * Math.sin((t * Math.PI * 2) / 4200);
    ctx.save();
    ctx.translate(PIVOT.x, PIVOT.y);
    ctx.rotate(tailRot);
    if (dragging) ctx.scale(0.92, 1);
    ctx.translate(-PIVOT.x, -PIVOT.y);
    ctx.drawImage(tailCanvas, OX, OY, CW * S, IMG_H * S);
    ctx.restore();

    // 身层覆盖接缝
    ctx.drawImage(bodyCanvas, OX, OY, CW * S, IMG_H * S);

    // 眨眼贴片
    if (t < blinkUntil) {
      ctx.fillStyle = furColor;
      for (const e of EYES) {
        ctx.beginPath();
        ctx.ellipse(e.x, e.y, 6.5, 6, 0, 0, Math.PI * 2);
        ctx.fill();
      }
    }
    ctx.filter = 'none';
    ctx.restore();

    // 食物飞入
    if (food) {
      const p = (t - food.start) / 600;
      if (p >= 1) {
        chewStart = t;
        addSparkles(MOUTH.x, MOUTH.y, 8);
        mood = Math.min(100, mood + food.val);
        updateRing();
        saveMood();
        showBubble(LINES_THANKS[(Math.random() * LINES_THANKS.length) | 0]);
        food = null;
      } else {
        const cx = (food.from.x + food.to.x) / 2;
        const cy = Math.min(food.from.y, food.to.y) - 60;
        const u = 1 - p;
        const x = u * u * food.from.x + 2 * u * p * cx + p * p * food.to.x;
        const y = u * u * food.from.y + 2 * u * p * cy + p * p * food.to.y;
        ctx.fillStyle = food.color;
        ctx.beginPath();
        ctx.arc(x, y, 6, 0, Math.PI * 2);
        ctx.fill();
        ctx.fillStyle = 'rgba(255,255,255,0.9)';
        ctx.beginPath();
        ctx.arc(x - 2, y - 2, 2, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // 星光粒子
    sparkles = sparkles.filter((s) => t - s.start < s.life);
    for (const s of sparkles) {
      const p = (t - s.start) / s.life;
      s.x += s.vx;
      s.y += s.vy;
      s.vy += 0.03;
      drawStar(s.x, s.y, 3.5 * (1 - p), 1 - p);
    }

    // 前景漂浮光点
    for (const pt of particles) {
      const y = pt.y + 6 * Math.sin(t / 900 + pt.p);
      const a = 0.25 + 0.55 * (0.5 + 0.5 * Math.sin(t / 700 + pt.p * 2));
      ctx.globalAlpha = a;
      ctx.fillStyle = '#DFFDFF';
      ctx.beginPath();
      ctx.arc(pt.x, y, 2.2, 0, Math.PI * 2);
      ctx.fill();
      ctx.globalAlpha = 1;
    }

    // 眨眼调度
    if (t > nextBlink) {
      blinkUntil = t + 150;
      nextBlink = t + 3000 + Math.random() * 3000;
    }

    requestAnimationFrame(frame);
  }

  // ---------- 事件 ----------
  canvas.addEventListener('mousedown', (e) => {
    if (e.button !== 0) return;
    down = true;
    moved = false;
    dragging = false;
    last = { x: e.screenX, y: e.screenY };
    closeMenu();
  });
  window.addEventListener('mousemove', (e) => {
    if (!down) return;
    const dx = e.screenX - last.x;
    const dy = e.screenY - last.y;
    if (!moved && Math.hypot(dx, dy) > 4) {
      moved = true;
      dragging = true;
    }
    if (moved) {
      window.api.moveWindow(dx, dy);
      last = { x: e.screenX, y: e.screenY };
    }
  });
  window.addEventListener('mouseup', (e) => {
    if (!down) return;
    down = false;
    if (dragging) {
      dragging = false;
    } else if (e.button === 0) {
      pet(performance.now());
    }
  });
  canvas.addEventListener('contextmenu', (e) => {
    e.preventDefault();
    openMenu(e.clientX, e.clientY);
  });
  document.addEventListener('mousedown', (e) => {
    if (!menuEl.contains(e.target)) closeMenu();
  });
  menuEl.addEventListener('click', (e) => {
    const item = e.target.closest('.item');
    if (item && !item.classList.contains('disabled')) feed(item, performance.now());
  });

  // 鼠标跟随（节流轮询）
  setInterval(async () => {
    try {
      const [cur, bounds] = await Promise.all([window.api.getCursor(), window.api.getBounds()]);
      if (!bounds) return;
      const cx = bounds.x + bounds.width / 2;
      const cy = bounds.y + bounds.height / 2;
      const dx = cur.x - cx;
      const dy = cur.y - cy;
      follow.x = Math.max(-4, Math.min(4, dx * 0.02));
      follow.y = Math.max(-3, Math.min(3, dy * 0.015));
      follow.rot = Math.max(-0.035, Math.min(0.035, dx * 0.00006));
    } catch {}
  }, 100);

  // 心情衰减：每 10 分钟 -1
  setInterval(() => {
    mood = Math.max(0, mood - 1);
    updateRing();
    saveMood();
  }, 10 * 60 * 1000);

  // 低落叹气
  setInterval(() => {
    if (mood < 30 && Math.random() < 0.5) {
      showBubble(LINES_SIGH[(Math.random() * LINES_SIGH.length) | 0]);
    }
  }, 45 * 1000);

  window.api.on('reset-mood', () => {
    mood = 80;
    updateRing();
    saveMood();
    showBubble('心情恢复啦！谢谢主人~');
  });

  // ---------- 启动 ----------
  (async function init() {
    const state = await window.api.loadState();
    if (state && Number.isFinite(state.mood)) mood = state.mood;
    updateRing();

    const img = new Image();
    img.onload = () => {
      const keyed = keyOut(img);
      buildLayers(keyed);
      makeTrayIcon(keyed);
      ready = true;
      console.info('[fox] renderer ready');
      requestAnimationFrame(frame);
    };
    img.src = await window.api.assetUrl('fox.png');
  })();
})();
