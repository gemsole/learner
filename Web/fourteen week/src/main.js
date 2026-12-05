(() => {
  'use strict';

  const STORAGE_KEY = 'js-event-lab-progress-v1';
  const exerciseNames = ['click', 'dblclick', 'mouse', 'keyboard'];
  const defaultState = {
    clickCount: 0,
    doubleCount: 0,
    mouseComplete: false,
    keyboardComplete: false
  };

  let state = { ...defaultState };
  let totalEvents = 0;
  let mouseInside = false;
  const touchPrimary = window.matchMedia('(hover: none), (pointer: coarse)').matches;
  let toastTimer;

  const elements = {
    tabs: Array.from(document.querySelectorAll('[data-exercise]')),
    panels: Array.from(document.querySelectorAll('[data-panel]')),
    progressCount: document.querySelector('#progressCount'),
    progressBar: document.querySelector('#progressBar'),
    completionBanner: document.querySelector('#completionBanner'),
    monitorEvent: document.querySelector('#monitorEvent'),
    monitorCount: document.querySelector('#monitorCount'),
    monitorMessage: document.querySelector('#monitorMessage'),
    monitorStatus: document.querySelector('#monitorStatus'),
    eventLog: document.querySelector('#eventLog'),
    saveState: document.querySelector('#saveState'),
    clickTarget: document.querySelector('#clickTarget'),
    clickFeedback: document.querySelector('#clickFeedback'),
    doubleTarget: document.querySelector('#doubleTarget'),
    doubleFeedback: document.querySelector('#doubleFeedback'),
    mouseTarget: document.querySelector('#mouseTarget'),
    mouseTargetTitle: document.querySelector('#mouseTargetTitle'),
    mouseTargetHint: document.querySelector('#mouseTargetHint'),
    mouseFeedback: document.querySelector('#mouseFeedback'),
    greetingForm: document.querySelector('#greetingForm'),
    nameInput: document.querySelector('#nameInput'),
    inputMirror: document.querySelector('#inputMirror'),
    charCount: document.querySelector('#charCount'),
    inputError: document.querySelector('#inputError'),
    keyReadout: document.querySelector('#keyReadout'),
    greetingOutput: document.querySelector('#greetingOutput'),
    toast: document.querySelector('#toast')
  };

  function loadProgress() {
    try {
      const saved = JSON.parse(localStorage.getItem(STORAGE_KEY));
      if (!saved || typeof saved !== 'object') return;

      state = {
        clickCount: Number.isFinite(saved.clickCount) ? Math.max(0, Math.floor(saved.clickCount)) : 0,
        doubleCount: Number.isFinite(saved.doubleCount) ? Math.max(0, Math.floor(saved.doubleCount)) : 0,
        mouseComplete: saved.mouseComplete === true,
        keyboardComplete: saved.keyboardComplete === true
      };
      elements.saveState.textContent = '已读取本机进度';
    } catch (error) {
      elements.saveState.textContent = '进度仅本次有效';
    }
  }

  function saveProgress() {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(state));
      elements.saveState.textContent = '已保存到本机';
    } catch (error) {
      elements.saveState.textContent = '进度仅本次有效';
    }
  }

  function isComplete(name) {
    if (name === 'click') return state.clickCount >= 3;
    if (name === 'dblclick') return state.doubleCount >= 2;
    if (name === 'mouse') return state.mouseComplete;
    return state.keyboardComplete;
  }

  function updateStatus(name, complete) {
    const status = document.querySelector(`#status-${name}`);
    const remainingClick = Math.max(0, 3 - state.clickCount);
    const remainingDouble = Math.max(0, 2 - state.doubleCount);

    status.classList.toggle('is-complete', complete);

    if (complete) {
      const completeMessages = {
        click: `已完成：累计单击 ${state.clickCount} 次`,
        dblclick: `已完成：累计双击 ${state.doubleCount} 次`,
        mouse: '已完成：捕捉到完整的移入与移出',
        keyboard: '已完成：输入与提交均成功'
      };
      status.textContent = completeMessages[name];
      return;
    }

    const pendingMessages = {
      click: `还差 ${remainingClick} 次单击`,
      dblclick: `还差 ${remainingDouble} 次双击`,
      mouse: '等待一次完整的移入与移出',
      keyboard: '等待输入有效内容并提交'
    };
    status.textContent = pendingMessages[name];
  }

  function renderProgress() {
    let completed = 0;

    exerciseNames.forEach((name) => {
      const complete = isComplete(name);
      const tab = document.querySelector(`#tab-${name}`);
      const tabState = document.querySelector(`#state-${name}`);

      if (complete) completed += 1;
      tab.classList.toggle('is-complete', complete);
      tabState.textContent = complete ? '已完成' : '待完成';
      updateStatus(name, complete);
    });

    elements.progressCount.textContent = `${completed} / 4`;
    elements.progressBar.value = completed;
    elements.progressBar.textContent = `${completed} / 4`;
    elements.progressBar.setAttribute('aria-label', `练习完成进度：${completed} / 4`);
    elements.completionBanner.hidden = completed !== 4;
  }

  function renderSavedExercises() {
    const colors = ['var(--p-mint)', 'var(--p-saffron)', 'var(--p-cyan)', 'var(--p-tomato)'];
    const color = colors[Math.floor(state.clickCount / 5) % colors.length];

    elements.clickTarget.style.setProperty('--button-color', color);
    elements.clickTarget.textContent = state.clickCount === 0 ? '点我一下' : `再点一下 · ${state.clickCount}`;
    elements.clickFeedback.textContent = state.clickCount === 0
      ? '还没有点击，当前计数为 0。'
      : `已单击 ${state.clickCount} 次，每满 5 次按钮颜色变化一次。`;

    const isRound = state.doubleCount % 2 === 1;
    elements.doubleTarget.classList.toggle('is-round', isRound);
    elements.doubleTarget.textContent = state.doubleCount === 0 ? '双击我' : `已双击 ${state.doubleCount} 次`;
    elements.doubleFeedback.textContent = state.doubleCount === 0
      ? '当前是方形，等待双击。'
      : `当前是${isRound ? '圆形' : '方形'}，已双击 ${state.doubleCount} 次。`;

    renderProgress();
  }

  function showExercise(name, moveFocus = false) {
    if (!exerciseNames.includes(name)) return;

    elements.tabs.forEach((tab) => {
      const selected = tab.dataset.exercise === name;
      tab.setAttribute('aria-selected', String(selected));
      tab.tabIndex = selected ? 0 : -1;
    });

    elements.panels.forEach((panel) => {
      panel.hidden = panel.dataset.panel !== name;
    });

    if (moveFocus) {
      const activePanel = document.querySelector(`[data-panel="${name}"]`);
      activePanel.querySelector('h3').focus({ preventScroll: true });
      document.querySelector('#practice').scrollIntoView({
        behavior: window.matchMedia('(prefers-reduced-motion: reduce)').matches ? 'auto' : 'smooth',
        block: 'start'
      });
    }
  }

  function timeNow() {
    return new Intl.DateTimeFormat('zh-CN', {
      hour: '2-digit',
      minute: '2-digit',
      second: '2-digit',
      hour12: false
    }).format(new Date());
  }

  function recordEvent(eventName, message) {
    totalEvents += 1;
    elements.monitorEvent.textContent = eventName.toUpperCase();
    elements.monitorCount.textContent = String(totalEvents).padStart(2, '0');
    elements.monitorMessage.textContent = message;
    elements.monitorStatus.textContent = '已响应';

    const item = document.createElement('li');
    const time = document.createElement('time');
    const text = document.createElement('span');
    time.textContent = timeNow();
    text.textContent = `${eventName} · ${message}`;
    item.append(time, text);
    elements.eventLog.prepend(item);

    while (elements.eventLog.children.length > 3) {
      elements.eventLog.lastElementChild.remove();
    }
  }

  function showToast(message) {
    window.clearTimeout(toastTimer);
    elements.toast.textContent = message;
    elements.toast.hidden = false;
    toastTimer = window.setTimeout(() => {
      elements.toast.hidden = true;
    }, 2400);
  }

  function setMouseState(inside, source) {
    if (mouseInside === inside) return;
    mouseInside = inside;
    elements.mouseTarget.classList.toggle('is-inside', inside);
    elements.mouseTarget.setAttribute('aria-pressed', String(inside));

    if (inside) {
      elements.mouseTargetTitle.textContent = '鼠标已移入';
      elements.mouseTargetHint.textContent = '现在移出区域';
      elements.mouseFeedback.textContent = '捕捉到 mouseenter：鼠标进入元素。';
      recordEvent('mouseenter', '鼠标进入目标区域');
    } else {
      elements.mouseTargetTitle.textContent = '鼠标已移出';
      elements.mouseTargetHint.textContent = '再次移入可以重复观察';
      elements.mouseFeedback.textContent = '捕捉到 mouseleave：鼠标离开元素。';

      if (!state.mouseComplete) {
        state.mouseComplete = true;
        saveProgress();
        renderProgress();
      }
      recordEvent('mouseleave', `鼠标离开目标区域（${source}）`);
    }
  }

  function resetPractice() {
    state = { ...defaultState };
    totalEvents = 0;
    mouseInside = false;

    elements.nameInput.value = '';
    elements.nameInput.removeAttribute('aria-invalid');
    elements.inputMirror.textContent = '等待输入';
    elements.charCount.textContent = `0 / ${elements.nameInput.maxLength}`;
    elements.inputError.textContent = '';
    elements.keyReadout.textContent = '—';
    elements.greetingOutput.textContent = '你好，未知的朋友！';

    elements.mouseTarget.classList.remove('is-inside');
    elements.mouseTarget.setAttribute('aria-pressed', 'false');
    elements.mouseTargetTitle.textContent = '鼠标移入这里';
    elements.mouseTargetHint.textContent = '然后再移出去';
    elements.mouseFeedback.textContent = '等待 mouseenter 事件。';

    elements.monitorEvent.textContent = 'READY';
    elements.monitorCount.textContent = '00';
    elements.monitorMessage.textContent = '进度已重置，去试试第一项练习吧。';
    elements.monitorStatus.textContent = '等待操作';
    elements.eventLog.replaceChildren();

    const item = document.createElement('li');
    const time = document.createElement('time');
    const text = document.createElement('span');
    time.textContent = '现在';
    text.textContent = '等待第一个交互事件';
    item.append(time, text);
    elements.eventLog.append(item);

    saveProgress();
    renderSavedExercises();
    showExercise('click');
    showToast('练习进度已重置，可以重新开始。');
  }

  elements.tabs.forEach((tab, index) => {
    tab.addEventListener('click', () => showExercise(tab.dataset.exercise));

    tab.addEventListener('keydown', (event) => {
      let nextIndex = null;
      if (event.key === 'ArrowDown' || event.key === 'ArrowRight') nextIndex = (index + 1) % elements.tabs.length;
      if (event.key === 'ArrowUp' || event.key === 'ArrowLeft') nextIndex = (index - 1 + elements.tabs.length) % elements.tabs.length;
      if (event.key === 'Home') nextIndex = 0;
      if (event.key === 'End') nextIndex = elements.tabs.length - 1;
      if (nextIndex === null) return;

      event.preventDefault();
      const nextTab = elements.tabs[nextIndex];
      showExercise(nextTab.dataset.exercise);
      nextTab.focus();
    });
  });

  document.querySelectorAll('[data-next]').forEach((button) => {
    button.addEventListener('click', () => showExercise(button.dataset.next, true));
  });

  elements.clickTarget.addEventListener('click', () => {
    state.clickCount += 1;
    saveProgress();
    renderSavedExercises();
    recordEvent('click', `按钮计数更新为 ${state.clickCount}`);

    if (state.clickCount === 3) showToast('第一项挑战完成：单击事件已掌握！');
  });

  elements.doubleTarget.addEventListener('dblclick', () => {
    state.doubleCount += 1;
    saveProgress();
    renderSavedExercises();
    recordEvent('dblclick', `形状切换为${state.doubleCount % 2 === 1 ? '圆形' : '方形'}`);

    if (state.doubleCount === 2) showToast('第二项挑战完成：双击事件已掌握！');
  });

  elements.mouseTarget.addEventListener('mouseenter', () => {
    if (!touchPrimary) setMouseState(true, '鼠标');
  });
  elements.mouseTarget.addEventListener('mouseleave', () => {
    if (!touchPrimary) setMouseState(false, '鼠标');
  });
  elements.mouseTarget.addEventListener('click', (event) => {
    if (touchPrimary || event.detail === 0) setMouseState(!mouseInside, '轻触或键盘');
  });

  elements.nameInput.addEventListener('input', (event) => {
    const value = event.target.value;
    elements.inputMirror.textContent = value || '等待输入';
    elements.charCount.textContent = `${value.length} / ${elements.nameInput.maxLength}`;
    elements.inputError.textContent = '';
    elements.nameInput.removeAttribute('aria-invalid');
    recordEvent('input', value ? `同步显示 ${value.length} 个字符` : '输入内容已清空');
  });

  elements.nameInput.addEventListener('keydown', (event) => {
    elements.keyReadout.textContent = event.key === ' ' ? 'Space' : event.key;
    recordEvent('keydown', `检测到 ${event.key === ' ' ? 'Space' : event.key} 键`);
  });

  elements.greetingForm.addEventListener('submit', (event) => {
    event.preventDefault();
    const name = elements.nameInput.value.trim();

    if (name.length < 2) {
      elements.nameInput.setAttribute('aria-invalid', 'true');
      elements.inputError.textContent = '请至少输入 2 个字符，再发送问候。';
      elements.greetingOutput.textContent = '还差一点点：先补全你的名字或昵称。';
      elements.nameInput.focus();
      recordEvent('submit', '内容不足 2 个字符，未通过验证');
      return;
    }

    elements.nameInput.removeAttribute('aria-invalid');
    elements.inputError.textContent = '';
    elements.greetingOutput.textContent = `你好，${name}！欢迎来到 JavaScript 交互世界。`;

    const firstCompletion = !state.keyboardComplete;
    state.keyboardComplete = true;
    saveProgress();
    renderProgress();
    recordEvent('submit', `问候已发送给 ${name}`);

    if (firstCompletion) showToast('第四项挑战完成：输入与提交已掌握！');
  });

  document.querySelector('#resetButton').addEventListener('click', () => {
    const confirmed = window.confirm('确定要清除四项练习进度并重新开始吗？');
    if (confirmed) resetPractice();
  });

  document.querySelector('#practiceAgainButton').addEventListener('click', resetPractice);

  loadProgress();
  if (state.keyboardComplete) {
    elements.greetingOutput.textContent = '这项挑战已完成，再输入一句问候吧！';
  }
  renderSavedExercises();
  showExercise('click');
})();
