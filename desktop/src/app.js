'use strict';
// InfiniTask — безкінечні задачі. Інтерфейс для macOS / Linux (Tauri). Формат файлу сумісний з Windows-версією.

const TAURI = window.__TAURI__;
const invoke = TAURI ? TAURI.core.invoke : mockInvoke;
const appWin = TAURI ? TAURI.window.getCurrentWindow() : null;
function mockInvoke(cmd, a) {   // для перегляду в браузері без Tauri
  const r = { load_data: () => localStorage.getItem('infinitask') || '', save_data: () => localStorage.setItem('infinitask', a.text),
    platform: () => 'linux', data_path: () => '~/.local/share/com.infinitask.app/tasks.txt', autostart_get: () => false,
    autostart_set: () => a.on, started_autostart: () => false };
  return Promise.resolve(r[cmd] ? r[cmd]() : null);
}

// ------------------------------------------------------------------ іконки
const P = {
  plus: '<path d="M12 5v14M5 12h14"/>', close: '<path d="M6 6l12 12M18 6L6 18"/>', min: '<path d="M5 12h14"/>',
  check: '<path d="M5 12.5l4.5 4.5L19 7.5"/>', back: '<path d="M15 5l-7 7 7 7"/>',
  gear: '<circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.8-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1.1-1.5 1.7 1.7 0 0 0-1.8.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.8 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1.1 1.7 1.7 0 0 0-.3-1.8l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.8.3H9a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.8-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.8V9a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z"/>',
  pin: '<path d="M9 3h6l-1 6 4 3v2H6v-2l4-3-1-6zM12 14v7"/>', pinOn: '<path fill="currentColor" d="M9 3h6l-1 6 4 3v2H6v-2l4-3-1-6z"/><path d="M12 14v7"/>',
  clock: '<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>', repeat: '<path d="M17 2l4 4-4 4"/><path d="M3 11V9a3 3 0 0 1 3-3h15"/><path d="M7 22l-4-4 4-4"/><path d="M21 13v2a3 3 0 0 1-3 3H3"/>',
  cal: '<rect x="3" y="5" width="18" height="16" rx="3"/><path d="M3 10h18M8 3v4M16 3v4"/>', list: '<path d="M9 6h11M9 12h11M9 18h11M4.5 6h.01M4.5 12h.01M4.5 18h.01"/>',
  undo: '<path d="M9 14L4 9l5-5"/><path d="M4 9h11a5 5 0 0 1 0 10h-3"/>', link: '<path d="M7 17L17 7M8 7h9v9"/>',
};
const ico = (n) => `<svg viewBox="0 0 24 24">${P[n]}</svg>`;
const esc = (s) => String(s).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

// ------------------------------------------------------------------ дані
const T_ONCE = 0, T_DAILY = 1, T_WEEKLY = 2, T_MONTHLY = 3, T_YEARLY = 4;
const DOW_S = ['пн', 'вт', 'ср', 'чт', 'пт', 'сб', 'нд'], DOW_C = ['Пн', 'Вт', 'Ср', 'Чт', 'Пт', 'Сб', 'Нд'];
const DOW_F = ['Понеділок', 'Вівторок', 'Середа', 'Четвер', "П'ятниця", 'Субота', 'Неділя'];
const MON_G = ['січня', 'лютого', 'березня', 'квітня', 'травня', 'червня', 'липня', 'серпня', 'вересня', 'жовтня', 'листопада', 'грудня'];
const REMIND_MIN = [0, 5, 15, 30, 60, 120], REMIND_TXT = ['Вимк', '5 хв', '15 хв', '30 хв', '1 год', '2 год'];

let tasks = [], nextId = 1;
const cfg = { remind: 3, popup: 1, topmost: 0, theme: 2, opacity: 100, widget: 0, rc: [[0, 0, 0, 0], [0, 0, 0, 0]] };
let undo = null, platform = 'linux', autostart = false, dataPath = '', sysDark = false;
let page = 'list', tab = 0, ed = null, toastTimer = 0;
let today = 0, nowMin = 0;

// ------------------------------------------------------------------ дати
function daysFromCivil(y, m, d) {
  y -= m <= 2 ? 1 : 0; const era = Math.floor(y / 400), yoe = y - era * 400;
  const doy = Math.floor((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5) + d - 1, doe = yoe * 365 + Math.floor(yoe / 4) - Math.floor(yoe / 100) + doy;
  return era * 146097 + doe - 719468;
}
function civil(z) {
  z += 719468; const era = Math.floor(z / 146097), doe = z - era * 146097;
  const yoe = Math.floor((doe - Math.floor(doe / 1460) + Math.floor(doe / 36524) - Math.floor(doe / 146096)) / 365);
  const doy = doe - (365 * yoe + Math.floor(yoe / 4) - Math.floor(yoe / 100)), mp = Math.floor((5 * doy + 2) / 153);
  const d = doy - Math.floor((153 * mp + 2) / 5) + 1, m = mp + (mp < 10 ? 3 : -9);
  return [yoe + era * 400 + (m <= 2 ? 1 : 0), m, d];
}
const dow = (z) => (((z % 7) + 7 + 3) % 7);
const dim = (y, m) => (m === 2 ? ((y % 4 === 0 && y % 100 !== 0) || y % 400 === 0 ? 29 : 28) : [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31][m - 1]);
function updateNow() { const n = new Date(); today = daysFromCivil(n.getFullYear(), n.getMonth() + 1, n.getDate()); nowMin = n.getHours() * 60 + n.getMinutes(); }
const pad2 = (n) => String(n).padStart(2, '0');

function prevOcc(t, day) {
  let [y, m] = civil(day);
  switch (t.type) {
    case T_DAILY: return day;
    case T_WEEKLY: { const mask = (t.param & 127) || 127; for (let i = 0; i < 7; i++) if ((mask >> dow(day - i)) & 1) return day - i; return day; }
    case T_MONTHLY: {
      let occ = daysFromCivil(y, m, Math.min(t.param, dim(y, m)));
      if (occ > day) { if (--m < 1) { m = 12; y--; } occ = daysFromCivil(y, m, Math.min(t.param, dim(y, m))); }
      return occ;
    }
    case T_YEARLY: {
      let mm = Math.floor(t.param / 100); const pd = t.param % 100; if (mm < 1 || mm > 12) mm = 1;
      let occ = daysFromCivil(y, mm, Math.min(pd, dim(y, mm)));
      if (occ > day) { y--; occ = daysFromCivil(y, mm, Math.min(pd, dim(y, mm))); }
      return occ;
    }
  }
  return day;
}
function nextOcc(t, day) { for (let z = day + 1; z < day + 800; z++) if (prevOcc(t, z) === z) return z; return day; }
const occOf = (t) => (t.type === T_ONCE ? 1 : prevOcc(t, today));
const isActive = (t) => t.type === T_ONCE || t.lastDone < prevOcc(t, today);
const subDone = (t, s) => !!s.doneOcc && s.doneOcc === occOf(t);
const subsDone = (t) => t.subs.filter((s) => subDone(t, s)).length;
const ST_OVERDUE = 0, ST_NOW = 1, ST_TODAY = 2, ST_LATER = 3, ST_NODATE = 4;
function taskDay(t) { if (t.type !== T_ONCE) return prevOcc(t, today); if (t.due) return t.due; return (t.tFrom >= 0 || t.tTo >= 0) ? today : 0; }
function status(t) {
  const day = taskDay(t);
  if (!day) return ST_NODATE; if (day < today) return ST_OVERDUE; if (day > today) return ST_LATER;
  if (t.tTo >= 0 && nowMin >= t.tTo) return ST_OVERDUE;
  if (t.tFrom >= 0 && nowMin >= t.tFrom) return ST_NOW;
  return ST_TODAY;
}
const dateShort = (z) => { const [, m, d] = civil(z); return `${DOW_S[dow(z)]}, ${pad2(d)}.${pad2(m)}`; };
const dateStr = (z) => { const [y, m, d] = civil(z); return `${pad2(d)}.${pad2(m)}.${y}`; };
const timeStr = (m) => `${pad2(Math.floor(m / 60))}:${pad2(m % 60)}`;
function timeRange(t) {
  if (t.tFrom >= 0 && t.tTo >= 0) return `${timeStr(t.tFrom)}–${timeStr(t.tTo)}`;
  if (t.tFrom >= 0) return 'з ' + timeStr(t.tFrom); if (t.tTo >= 0) return 'до ' + timeStr(t.tTo); return '';
}
function repeatDesc(t) {
  switch (t.type) {
    case T_ONCE: return 'один раз'; case T_DAILY: return 'щодня';
    case T_WEEKLY: { const m = t.param & 127; if (m === 127) return 'щодня'; if (m === 31) return 'по буднях'; if (m === 96) return 'по вихідних';
      return 'щотижня: ' + DOW_S.filter((_, i) => (m >> i) & 1).join(', '); }
    case T_MONTHLY: return `щомісяця, ${t.param}-го`;
    case T_YEARLY: return `щороку, ${t.param % 100} ${MON_G[(Math.floor(t.param / 100) + 11) % 12]}`;
  }
  return '';
}
const activeCount = () => tasks.filter(isActive).length;
const overdueCount = () => tasks.filter((t) => isActive(t) && status(t) === ST_OVERDUE).length;
const findTask = (id) => tasks.find((t) => t.id === id);

// ------------------------------------------------------------------ файл (той самий формат, що й у Windows-версії)
const clean = (s) => String(s).replace(/[\t\r\n]/g, ' ').trim();
function parse(text) {
  tasks = [];
  for (let line of text.replace(/^﻿/, '').split(/\r?\n/)) {
    const f = line.split('\t'), n = (i) => parseInt(f[i], 10) || 0;
    if (f[0] === 'CFG2') {
      Object.assign(cfg, { remind: n(1), popup: n(2), topmost: n(3), theme: n(4), opacity: n(5) || 100, widget: n(6) });
      cfg.rc = [[n(7), n(8), n(9), n(10)], [n(11), n(12), n(13), n(14)]];
    } else if (f[0] === 'CFG') { cfg.remind = Math.min(n(1), 5); cfg.popup = n(2); cfg.topmost = n(3); }
    else if (f[0] === 'T2' && f.length >= 10) {
      const t = { id: n(1), type: n(2), param: n(3), due: n(4), lastDone: n(5), created: n(6), tFrom: parseInt(f[7], 10), tTo: parseInt(f[8], 10), text: f.slice(9).join(' '), subs: [] };
      if (isNaN(t.tFrom)) t.tFrom = -1; if (isNaN(t.tTo)) t.tTo = -1;
      if (t.type >= 0 && t.type <= 4) { tasks.push(t); nextId = Math.max(nextId, t.id + 1); }
    } else if (f[0] === 'S' && tasks.length) tasks[tasks.length - 1].subs.push({ doneOcc: n(1), text: f.slice(2).join(' ') });
    else if (f[0] === 'T' && f.length >= 8) {   // формат першої версії
      const ot = n(2); let type = T_ONCE, param = n(3);
      if (ot === 1) type = T_DAILY; else if (ot === 2) { type = T_WEEKLY; param = 31; } else if (ot === 3) { type = T_WEEKLY; param = 1 << (param % 7); }
      else if (ot === 4) type = T_MONTHLY; else if (ot === 5) type = T_YEARLY; else if (ot !== 0) continue;
      tasks.push({ id: n(1), type, param, due: n(4), lastDone: n(5), created: n(6), tFrom: -1, tTo: -1, text: f.slice(7).join(' '), subs: [] });
      nextId = Math.max(nextId, n(1) + 1);
    }
  }
  cfg.remind = Math.min(Math.max(cfg.remind, 0), 5); cfg.theme = Math.min(Math.max(cfg.theme, 0), 2); cfg.opacity = Math.min(Math.max(cfg.opacity, 30), 100);
}
function serialize() {
  let s = '﻿' + ['CFG2', cfg.remind, cfg.popup, cfg.topmost, cfg.theme, cfg.opacity, cfg.widget, ...cfg.rc[0], ...cfg.rc[1]].join('\t') + '\r\n';
  for (const t of tasks) {
    s += ['T2', t.id, t.type, t.param, t.due, t.lastDone, t.created, t.tFrom, t.tTo, clean(t.text)].join('\t') + '\r\n';
    for (const x of t.subs) s += ['S', x.doneOcc, clean(x.text)].join('\t') + '\r\n';
  }
  return s;
}
let saveTimer = 0;
function save() { clearTimeout(saveTimer); saveTimer = setTimeout(() => invoke('save_data', { text: serialize() }).catch(console.error), 150); }

// ------------------------------------------------------------------ дії
function showToast(msg) {
  const el = document.getElementById('toast');
  el.innerHTML = `<span class="msg">${esc(msg)}</span>` + (undo ? `<button data-act="undo">${ico('undo')}Повернути</button>` : '');
  el.classList.remove('hidden'); clearTimeout(toastTimer); toastTimer = setTimeout(() => el.classList.add('hidden'), 8000);
}
function completeTask(id, before) {
  const t = findTask(id); if (!t) return; updateNow();
  undo = { copy: structuredClone(before || t), removed: t.type === T_ONCE };
  if (t.type === T_ONCE) tasks = tasks.filter((x) => x.id !== id);
  else { const occ = prevOcc(t, today); t.lastDone = occ; t.subs.forEach((s) => (s.doneOcc = occ)); }
  save(); refresh(); showToast('Виконано: ' + undo.copy.text);
}
function toggleSub(id, i) {
  const t = findTask(id); if (!t || !t.subs[i]) return; updateNow();
  const before = structuredClone(t), s = t.subs[i];
  s.doneOcc = subDone(t, s) ? 0 : occOf(t);
  if (subsDone(t) === t.subs.length) return completeTask(id, before);
  save(); refresh();
}
function doUndo() {
  if (!undo) return;
  if (undo.removed) tasks.push(undo.copy); else { const i = tasks.findIndex((t) => t.id === undo.copy.id); if (i >= 0) tasks[i] = undo.copy; }
  undo = null; document.getElementById('toast').classList.add('hidden'); save(); refresh();
}
function deleteTask(id) {
  const t = findTask(id); if (!t) return;
  if (!confirm('Видалити задачу назавжди?\n\n' + t.text)) return;
  undo = { copy: structuredClone(t), removed: true }; tasks = tasks.filter((x) => x.id !== id);
  save(); page = 'list'; refresh(); showToast('Видалено: ' + t.text);
}

// ------------------------------------------------------------------ рендер
function chipsFor(t, st, allView) {
  const c = [], act = isActive(t), tr = timeRange(t);
  if (tr) c.push(['clock', tr, act && st === ST_NOW ? 'now' : act && st === ST_OVERDUE && taskDay(t) === today ? 'bad' : '']);
  if (t.type === T_ONCE) {
    if (t.due) {
      if (t.due < today) c.push(['cal', 'прострочено, ' + dateShort(t.due), 'bad']);
      else if (t.due === today) c.push(['cal', 'сьогодні', 'warn']);
      else if (t.due === today + 1) c.push(['cal', 'завтра', '']);
      else c.push(['cal', 'до ' + dateShort(t.due), '']);
    }
  } else {
    c.push(['repeat', repeatDesc(t), '']);
    if (act) { const occ = prevOcc(t, today); if (occ < today) c.push(['cal', 'з ' + dateShort(occ), 'bad']); }
    else if (allView) c.push(['cal', 'наступна: ' + dateShort(nextOcc(t, today)), '']);
  }
  if (t.subs.length) { const d = act ? subsDone(t) : 0; c.push(['list', `${d}/${t.subs.length}`, d === t.subs.length ? 'ok' : '']); }
  return c;
}
function cardHTML(t, st) {
  const act = isActive(t), mark = act && tab === 0 ? (st === ST_OVERDUE ? ' bad' : st === ST_NOW ? ' now' : '') : '';
  const chips = chipsFor(t, st, tab === 1);
  let h = `<div class="card${mark}${act ? '' : ' inactive'}" data-act="edit" data-id="${t.id}">`;
  h += act ? `<button class="check" data-act="done" data-id="${t.id}" title="Виконано">${ico('check')}</button>` : `<span class="rep-ico">${ico('repeat')}</span>`;
  h += `<div class="title">${esc(t.text)}</div>`;
  if (chips.length) h += '<div class="chips">' + chips.map(([i, s, k]) => `<span class="chip ${k}">${ico(i)}${esc(s)}</span>`).join('') + '</div>';
  if (t.subs.length) {
    h += '<div class="subs">' + t.subs.map((s, i) => {
      const d = act && subDone(t, s);
      return `<div class="subrow${d ? ' done' : ''}" ${act ? `data-act="sub" data-id="${t.id}" data-i="${i}"` : ''}><span class="dot">${act ? ico('check') : ''}</span><span>${esc(s.text)}</span></div>`;
    }).join('') + '</div>';
  }
  return h + '</div>';
}
function renderList() {
  const n = activeCount(), od = overdueCount(), [, m, d] = civil(today);
  let h = `<div class="head"><div style="min-width:0"><h1>${DOW_F[dow(today)]}, ${d} ${MON_G[m - 1]}</h1>
    <div class="sub">${n ? 'До виконання: ' + n : 'Усе виконано — так тримати!'}${od ? `<span class="bad">  ·  прострочено: ${od}</span>` : ''}</div></div>
    <button class="btn primary" data-act="add" style="margin-top:6px">${ico('plus')}Задача</button></div>
    <div class="seg tabs"><button class="${tab === 0 ? 'on' : ''}" data-act="tab" data-i="0">Поточні&nbsp; ${n}</button><button class="${tab === 1 ? 'on' : ''}" data-act="tab" data-i="1">Усі задачі&nbsp; ${tasks.length}</button></div>
    <div class="list" id="list">`;
  const v = tasks.filter((t) => tab === 1 || isActive(t));
  if (!v.length) h += `<div class="empty"><div class="big">${ico('check')}</div><h2>${tab === 0 ? 'Усе виконано!' : 'Задач ще немає'}</h2><p>Натисни «+ Задача», щоб додати нову</p></div>`;
  if (tab === 0) {
    const key = (t) => taskDay(t) * 4000 + (t.tFrom >= 0 ? t.tFrom : t.tTo >= 0 ? t.tTo : 2000);
    v.sort((a, b) => key(a) - key(b) || a.id - b.id);
    const names = ['ПРОСТРОЧЕНО', 'ЗАРАЗ', 'СЬОГОДНІ', 'ЗГОДОМ', 'БЕЗ ТЕРМІНУ'], cls = ['bad', 'now', '', '', ''];
    for (let st = 0; st < 5; st++) {
      const g = v.filter((t) => status(t) === st); if (!g.length) continue;
      h += `<div class="group ${cls[st]}">${cls[st] ? '<i></i>' : ''}${names[st]}  ·  ${g.length}</div>` + g.map((t) => cardHTML(t, st)).join('');
    }
  } else {
    v.sort((a, b) => a.type - b.type || a.text.localeCompare(b.text, 'uk'));
    const names = ['ОДНОРАЗОВІ', 'ЩОДНЯ', 'ЩОТИЖНЯ', 'ЩОМІСЯЦЯ', 'ЩОРОКУ'];
    for (let ty = 0; ty < 5; ty++) {
      const g = v.filter((t) => t.type === ty); if (!g.length) continue;
      h += `<div class="group">${names[ty]}  ·  ${g.length}</div>` + g.map((t) => cardHTML(t, status(t))).join('');
    }
  }
  return h + '</div>';
}
function seg(items, sel, act) { return '<div class="seg">' + items.map((s, i) => `<button class="${i === sel ? 'on' : ''}" data-act="${act}" data-i="${i}">${s}</button>`).join('') + '</div>'; }
function renderEditor() {
  const t = ed.type, v = ed.v;
  let h = `<div class="pagehead"><button class="back" data-act="cancel">${ico('back')}</button><h1>${ed.id ? 'Редагування задачі' : 'Нова задача'}</h1></div><div class="form">
    <div class="label" style="margin-top:4px">Що треба зробити</div><input class="field" id="f-title" maxlength="300" placeholder="Напр.: Відправити звіт" value="${esc(v.title)}">
    <div class="label">Повторення</div>${seg(['Один раз', 'Щодня', 'Щотижня', 'Щомісяця', 'Щороку'], t, 'type')}`;
  if (t === T_ONCE) h += `<div class="label">Дата (необов'язково)</div><div class="row"><input class="field" id="f-date" style="width:150px;flex:none" placeholder="дд.мм.рррр" value="${esc(v.date)}">
      <button class="pill" data-act="dchip" data-i="0">Сьогодні</button><button class="pill" data-act="dchip" data-i="1">Завтра</button><button class="pill" data-act="dchip" data-i="2">Без дати</button></div>`;
  else if (t === T_WEEKLY) h += `<div class="label">Дні тижня</div><div class="dows">${DOW_C.map((n, i) => `<button class="${(ed.mask >> i) & 1 ? 'on' : ''}${i >= 5 ? ' we' : ''}" data-act="dow" data-i="${i}">${n}</button>`).join('')}<button class="preset" data-act="workdays">Будні</button></div>`;
  else if (t === T_MONTHLY) h += `<div class="label">Число місяця (1–31)</div><div class="row"><input class="field" id="f-day" style="width:90px" inputmode="numeric" placeholder="10" value="${esc(v.day)}"><span class="hint">якщо в місяці менше днів — в останній день</span></div>`;
  else if (t === T_YEARLY) h += `<div class="label">Дата (дд.мм)</div><div class="row"><input class="field" id="f-ydate" style="width:120px" placeholder="дд.мм" value="${esc(v.ydate)}"><span class="hint">дні народження, річниці, звіти</span></div>`;
  h += `<div class="label">Час (необов'язково)</div><div class="row"><span class="hint" style="margin:0 2px 0 0">з</span><input class="field" id="f-from" style="width:96px" placeholder="гг:хв" value="${esc(v.from)}">
      <span class="hint" style="margin:0 2px">до</span><input class="field" id="f-to" style="width:96px" placeholder="гг:хв" value="${esc(v.to)}"><span class="hint">нагадаю в цей час</span></div>
    <div class="label">Підзадачі — кожна з нового рядка (необов'язково)</div><textarea class="field" id="f-subs" placeholder="Іванову&#10;Петренку&#10;Сидоренко">${esc(v.subs)}</textarea>`;
  if (t !== T_ONCE) h += `<div class="togrow" data-act="now" style="min-height:44px;margin-top:8px"><span class="toggle${ed.showNow ? ' on' : ''}"></span><div class="txt">Показати вже зараз, не чекати наступного разу</div></div>`;
  h += `<div class="err">${esc(ed.error || '')}</div></div>
    <div class="actions">${ed.id ? '<button class="btn danger" data-act="delete">Видалити</button>' : ''}<span class="grow"></span>
    <button class="btn neutral" data-act="cancel">Скасувати</button><button class="btn primary" data-act="save">${ico('check')}${ed.id ? 'Зберегти' : 'Додати'}</button></div>`;
  return h;
}
function togRow(idx, t1, t2, on, enabled = true) {
  return `<div class="togrow${enabled ? '' : ' disabled'}" ${enabled ? `data-act="toggle" data-i="${idx}"` : ''}><div class="txt"><div class="t1">${t1}</div><div class="t2">${t2}</div></div><span class="toggle${on ? ' on' : ''}${enabled ? '' : ' disabled'}"></span></div>`;
}
function renderSettings() {
  const mac = platform === 'macos';
  return `<div class="pagehead"><button class="back" data-act="back">${ico('back')}</button><h1>Налаштування</h1></div><div class="form" style="padding:0 16px">
    <div class="section">ВИГЛЯД</div><div class="box"><div class="lbl">Тема</div>${seg(['Світла', 'Темна', 'Системна'], cfg.theme, 'theme')}
      <div class="line" style="margin-top:14px"></div><div class="lbl row" style="justify-content:space-between">Прозорість вікна <span class="val" id="opv">${cfg.opacity}%</span></div>
      <div class="slider"><input type="range" id="opacity" min="30" max="100" step="5" value="${cfg.opacity}"></div></div>
    <div class="section">НАГАДУВАННЯ</div><div class="box"><div class="lbl">Нагадувати про невиконані задачі</div>${seg(REMIND_TXT, cfg.remind, 'remind')}
      <div class="line" style="margin-top:14px"></div>${togRow(0, 'Виводити вікно на передній план', 'під час нагадування (не у режимі віджета)', cfg.popup)}</div>
    <div class="section">РОЗМІЩЕННЯ ТА ЗАПУСК</div><div class="box">
      ${togRow(1, 'Закріпити на робочому столі', 'віджет під усіма вікнами' + (mac ? '' : ', без кнопки на панелі задач'), cfg.widget)}<div class="line"></div>
      ${togRow(2, 'Завжди поверх інших вікон', cfg.widget ? 'недоступно в режимі віджета' : 'вікно не ховається за іншими', cfg.topmost && !cfg.widget, !cfg.widget)}<div class="line"></div>
      ${togRow(3, mac ? 'Запускати при вході в macOS' : 'Запускати разом із системою', 'автозавантаження при вході', autostart)}
      ${mac ? '' : `<div class="line"></div><button class="link" data-act="shortcut">${ico('link')}Створити ярлик на робочому столі</button>`}</div>
    <div class="foot">Файл із задачами: ${esc(dataPath)}<br><br>InfiniTask 2.0 · ${mac ? '⌘' : 'Ctrl'}+N — нова задача, ${mac ? '⌘' : 'Ctrl'}+Z — повернути</div></div>`;
}
function render() {
  updateNow();
  const pg = document.getElementById('page'), list = document.getElementById('list'), sc = list ? list.scrollTop : 0;
  const form = pg.querySelector('.form'), fsc = form ? form.scrollTop : 0;
  pg.innerHTML = page === 'list' ? renderList() : page === 'edit' ? renderEditor() : renderSettings();
  const nl = document.getElementById('list'); if (nl) nl.scrollTop = sc;
  const nf = pg.querySelector('.form'); if (nf && page === 'settings') nf.scrollTop = fsc;
  document.getElementById('tb-settings').innerHTML = ico('gear');
  document.getElementById('tb-settings').classList.toggle('on', page === 'settings');
  document.getElementById('tb-pin').innerHTML = ico(cfg.widget ? 'pinOn' : 'pin');
  document.getElementById('tb-pin').classList.toggle('on', !!cfg.widget);
  document.getElementById('tb-min').innerHTML = ico('min');
  document.getElementById('tb-close').innerHTML = ico('close');
  const op = document.getElementById('opacity');
  if (op) op.oninput = () => { cfg.opacity = +op.value; document.getElementById('opv').textContent = cfg.opacity + '%'; applyOpacity(); save(); };
}
function refresh() {
  updateNow(); const n = activeCount(), od = overdueCount();
  document.title = n ? `InfiniTask (${n})` : 'InfiniTask';
  if (page !== 'edit') render();
  invoke('set_tray', { count: n, overdue: od, tip: n ? `InfiniTask — треба виконати: ${n}` + (od ? ` (прострочено: ${od})` : '') : 'InfiniTask — усе виконано' }).catch(() => {});
}

// ------------------------------------------------------------------ редактор
function openEditor(id) {
  updateNow(); const src = id ? findTask(id) : null; if (id && !src) return;
  const t = src || { type: T_ONCE, param: 0, due: 0, tFrom: -1, tTo: -1, text: '', subs: [] }, [y, m, d] = civil(today);
  ed = { id, type: t.type, mask: t.type === T_WEEKLY ? t.param & 127 : 1 << dow(today), showNow: false, error: '',
    v: { title: t.text, date: t.type === T_ONCE && t.due ? dateStr(t.due) : '', day: String(t.type === T_MONTHLY ? t.param : d),
      ydate: t.type === T_YEARLY ? `${pad2(t.param % 100)}.${pad2(Math.floor(t.param / 100))}` : `${pad2(d)}.${pad2(m)}`,
      from: t.tFrom >= 0 ? timeStr(t.tFrom) : '', to: t.tTo >= 0 ? timeStr(t.tTo) : '', subs: t.subs.map((s) => s.text).join('\n') } };
  page = 'edit'; render(); const f = document.getElementById('f-title'); f.focus(); f.select();
}
function readEditor() {
  const g = (id) => { const e = document.getElementById(id); return e ? e.value : null; };
  for (const [k, id] of [['title', 'f-title'], ['date', 'f-date'], ['day', 'f-day'], ['ydate', 'f-ydate'], ['from', 'f-from'], ['to', 'f-to'], ['subs', 'f-subs']]) {
    const v = g(id); if (v !== null) ed.v[k] = v;
  }
}
function parseTime(s) {
  s = s.trim(); if (!s) return -1;
  let mt = s.match(/^(\d{1,2})\D(\d{1,2})$/), h, m;
  if (mt) { h = +mt[1]; m = +mt[2]; } else if (/^\d{1,4}$/.test(s)) { const n = +s; if (n >= 100) { h = Math.floor(n / 100); m = n % 100; } else { h = n; m = 0; } } else return null;
  if (h > 24 || m > 59 || (h === 24 && m)) return null; return h * 60 + m;
}
function parseDate(s, needYear) {
  s = s.trim(); if (!s) return 0;
  const mt = s.match(/^(\d{1,2})\D(\d{1,2})(?:\D(\d{2,4}))?$/); if (!mt) return null;
  const d = +mt[1], m = +mt[2]; let y = mt[3] ? +mt[3] : civil(today)[0]; if (y < 100) y += 2000;
  if (m < 1 || m > 12 || d < 1) return null;
  if (!needYear) return d <= (m === 2 ? 29 : dim(2001, m)) ? m * 100 + d : null;
  if (d > dim(y, m)) return null;
  let z = daysFromCivil(y, m, d); if (!mt[3] && z < today) z = daysFromCivil(y + 1, m, Math.min(d, dim(y + 1, m)));
  return z;
}
function saveEditor() {
  readEditor(); updateNow(); const v = ed.v;
  const fail = (msg, id) => { ed.error = msg; render(); if (id) document.getElementById(id)?.focus(); };
  const title = clean(v.title); if (!title) return fail('Напиши, що треба зробити', 'f-title');
  const type = ed.type; let param = 0, due = 0;
  if (type === T_ONCE) { due = parseDate(v.date, true); if (due === null) return fail('Невірна дата. Формат: дд.мм.рррр, напр. 05.12.2026', 'f-date'); }
  else if (type === T_WEEKLY) { param = ed.mask; if (!param) return fail('Обери хоча б один день тижня'); }
  else if (type === T_MONTHLY) { param = parseInt(v.day, 10); if (!(param >= 1 && param <= 31)) return fail('Число місяця має бути від 1 до 31', 'f-day'); }
  else if (type === T_YEARLY) { param = parseDate(v.ydate, false); if (!param) return fail('Невірна дата. Формат: дд.мм, напр. 25.12', 'f-ydate'); }
  const tf = parseTime(v.from), tt = parseTime(v.to);
  if (tf === null) return fail('Невірний час. Формат: гг:хв, напр. 11:00', 'f-from');
  if (tt === null) return fail('Невірний час. Формат: гг:хв, напр. 12:00', 'f-to');
  if (tf >= 0 && tt >= 0 && tt <= tf) return fail('Час «до» має бути пізніше, ніж «з»', 'f-to');
  const src = ed.id ? findTask(ed.id) : null, old = src ? src.subs : [];
  const subs = v.subs.split('\n').map((l) => clean(l).replace(/^[-•*]+\s*/, '')).filter(Boolean)
    .map((text) => ({ text, doneOcc: (old.find((o) => o.text === text) || {}).doneOcc || 0 }));
  const t = src ? structuredClone(src) : { id: nextId++, created: today, lastDone: 0 };
  const changed = !src || type !== src.type || param !== src.param;
  Object.assign(t, { text: title, type, param, due, tFrom: tf, tTo: tt, subs });
  if (type !== T_ONCE) { if (ed.showNow) t.lastDone = 0; else if (changed) { const occ = prevOcc(t, today); t.lastDone = occ === today ? 0 : occ; } }
  if (src) Object.assign(src, t); else tasks.push(t);
  save(); page = 'list'; refresh();
}

// ------------------------------------------------------------------ тема, прозорість, режими вікна
function applyTheme() {
  const dark = cfg.theme === 1 || (cfg.theme === 2 && sysDark);
  document.documentElement.dataset.theme = dark ? 'dark' : 'light';
  if (appWin) appWin.setTheme(cfg.theme === 2 ? null : dark ? 'dark' : 'light').catch(() => {});
}
function applyOpacity() { document.documentElement.style.setProperty('--op', cfg.opacity / 100); }
const D = TAURI && TAURI.dpi;
async function saveRect() {
  if (!appWin || !(await appWin.isVisible()) || (await appWin.isMinimized())) return;
  const p = await appWin.outerPosition(), s = await appWin.outerSize();
  cfg.rc[cfg.widget ? 1 : 0] = [p.x, p.y, p.x + s.width, p.y + s.height]; save();
}
async function placeWindow() {
  let r = cfg.rc[cfg.widget ? 1 : 0];
  if (r[2] - r[0] < 200) {
    const mon = await TAURI.window.currentMonitor(); if (!mon) return;
    const sf = mon.scaleFactor, w = Math.round((cfg.widget ? 400 : 460) * sf), h = Math.round(Math.min(cfg.widget ? 600 : 680, mon.size.height / sf - 80) * sf);
    const x = cfg.widget ? mon.position.x + mon.size.width - w - Math.round(24 * sf) : mon.position.x + Math.round((mon.size.width - w) / 2);
    const y = cfg.widget ? mon.position.y + Math.round(48 * sf) : mon.position.y + Math.round((mon.size.height - h) / 2);
    r = [x, y, x + w, y + h];
  }
  await appWin.setSize(new D.PhysicalSize(r[2] - r[0], r[3] - r[1]));
  await appWin.setPosition(new D.PhysicalPosition(r[0], r[1]));
}
async function applyWindowMode(first) {
  document.documentElement.classList.toggle('widget', !!cfg.widget);
  if (!appWin) return;
  if (!first) await saveRectFor(cfg.widget ? 0 : 1);
  try {
    await appWin.setAlwaysOnTop(!cfg.widget && !!cfg.topmost);
    await appWin.setAlwaysOnBottom(!!cfg.widget);
    await appWin.setSkipTaskbar(!!cfg.widget);
    await placeWindow();
  } catch (e) { console.error(e); }
}
async function saveRectFor(mode) {
  if (!(await appWin.isVisible())) return;
  const p = await appWin.outerPosition(), s = await appWin.outerSize(); cfg.rc[mode] = [p.x, p.y, p.x + s.width, p.y + s.height];
}
async function showMain(focus = true) {
  if (!appWin) return;
  await appWin.unminimize().catch(() => {}); await appWin.show();
  if (focus) await appWin.setFocus().catch(() => {});
}

// ------------------------------------------------------------------ нагадування
let lastAbs = 0, minutes = 0;
function remind(startup) {
  refresh(); const n = activeCount(); if (!n) return;
  const v = tasks.filter(isActive).sort((a, b) => status(a) - status(b) || taskDay(a) - taskDay(b));
  let body = v.slice(0, 5).map((t) => '• ' + t.text.slice(0, 60) + (timeRange(t) ? `  (${timeRange(t)})` : '')).join('\n');
  if (v.length > 5) body += `\n…і ще ${v.length - 5}`;
  const od = overdueCount();
  invoke('notify', { title: `Невиконаних задач: ${n}` + (od ? ` (прострочено: ${od})` : ''), body }).catch(() => {});
  if (cfg.popup && !startup && !cfg.widget) showMain();
}
function tick() {
  const prevDay = today; updateNow();
  const abs = today * 1440 + nowMin; if (!lastAbs) lastAbs = abs;
  if (abs === lastAbs && prevDay === today) return;
  const from = lastAbs, delta = abs - from; lastAbs = abs; let timed = false;
  if (delta > 0 && delta < 180) for (const t of tasks) {
    if (!isActive(t) || taskDay(t) !== today) continue; const s = today * 1440;
    if (t.tFrom >= 0 && from < s + t.tFrom && s + t.tFrom <= abs) { invoke('notify', { title: 'Час для задачі  ' + timeRange(t), body: t.text }).catch(() => {}); timed = true; }
    else if (t.tTo >= 0 && from < s + t.tTo && s + t.tTo <= abs) { invoke('notify', { title: 'Час вийшов — задача не виконана', body: `${t.text}  (${timeRange(t)})` }).catch(() => {}); timed = true; }
  }
  refresh();
  if (timed) { minutes = 0; if (cfg.popup && !cfg.widget) showMain(); return; }
  if (prevDay !== today) { minutes = 0; remind(false); return; }
  minutes += Math.max(1, delta);
  if (REMIND_MIN[cfg.remind] && minutes >= REMIND_MIN[cfg.remind]) { minutes = 0; remind(false); }
}

// ------------------------------------------------------------------ події
document.addEventListener('click', async (e) => {
  const el = e.target.closest('[data-act]'); if (!el) return;
  const act = el.dataset.act, id = +el.dataset.id || 0, i = +el.dataset.i || 0;
  e.stopPropagation();
  switch (act) {
    case 'close': if (page === 'edit') { page = 'list'; render(); } await saveRect(); appWin ? appWin.hide() : null; break;
    case 'min': appWin && appWin.minimize(); break;
    case 'pin': case 'tray-widget': cfg.widget = cfg.widget ? 0 : 1; await applyWindowMode(false); save(); render(); break;
    case 'settings': page = page === 'settings' ? 'list' : 'settings'; render(); break;
    case 'back': page = 'list'; render(); break;
    case 'add': openEditor(0); break;
    case 'tab': tab = i; render(); document.getElementById('list').scrollTop = 0; break;
    case 'done': completeTask(id); break;
    case 'sub': toggleSub(id, i); break;
    case 'edit': openEditor(id); break;
    case 'undo': doUndo(); break;
    case 'save': saveEditor(); break;
    case 'cancel': page = 'list'; refresh(); break;
    case 'delete': deleteTask(ed.id); break;
    case 'type': readEditor(); ed.type = i; ed.error = ''; render(); break;
    case 'dow': readEditor(); ed.mask ^= 1 << i; render(); break;
    case 'workdays': readEditor(); ed.mask = ed.mask === 31 ? 127 : 31; render(); break;
    case 'now': readEditor(); ed.showNow = !ed.showNow; render(); break;
    case 'dchip': readEditor(); ed.v.date = i === 0 ? dateStr(today) : i === 1 ? dateStr(today + 1) : ''; ed.error = ''; render(); break;
    case 'theme': cfg.theme = i; applyTheme(); save(); render(); break;
    case 'remind': cfg.remind = i; minutes = 0; save(); render(); break;
    case 'toggle':
      if (i === 0) cfg.popup = cfg.popup ? 0 : 1;
      else if (i === 1) { cfg.widget = cfg.widget ? 0 : 1; await applyWindowMode(false); }
      else if (i === 2) { cfg.topmost = cfg.topmost ? 0 : 1; appWin && appWin.setAlwaysOnTop(!!cfg.topmost); }
      else if (i === 3) {
        try { autostart = await invoke('autostart_set', { on: !autostart }); }
        catch (err) { alert('Не вдалося змінити автозапуск: ' + err); }
      }
      save(); render(); break;
    case 'shortcut':
      try { await invoke('create_desktop_shortcut'); showToast('Ярлик створено на робочому столі'); }
      catch (err) { alert('Не вдалося створити ярлик: ' + err); }
      break;
  }
});
document.addEventListener('mousedown', (e) => {
  const rz = e.target.closest('[data-resize]');
  if (rz && appWin) { e.preventDefault(); appWin.startResizeDragging(rz.dataset.resize).catch(() => {}); }
});
document.addEventListener('input', () => { if (page === 'edit' && ed && ed.error) { ed.error = ''; const er = document.querySelector('.err'); if (er) er.textContent = ''; } });
document.addEventListener('keydown', (e) => {
  const mod = e.ctrlKey || e.metaKey, inField = /INPUT|TEXTAREA/.test(document.activeElement.tagName);
  if (mod && e.key.toLowerCase() === 'n' || (e.key === 'Insert' && !inField)) { e.preventDefault(); openEditor(0); }
  else if (mod && e.key.toLowerCase() === 'z' && !inField) { e.preventDefault(); doUndo(); }
  else if (e.key === 'Escape' && page !== 'list') { page = 'list'; refresh(); }
  else if (e.key === 'Enter' && page === 'edit' && document.activeElement.tagName === 'INPUT') { e.preventDefault(); saveEditor(); }
});
document.addEventListener('contextmenu', (e) => { if (!/INPUT|TEXTAREA/.test(e.target.tagName)) e.preventDefault(); });

// ------------------------------------------------------------------ старт
async function init() {
  platform = await invoke('platform') || 'linux';
  if (platform !== 'macos' && platform !== 'linux') document.documentElement.classList.add('no-round');
  parse(await invoke('load_data') || '');
  dataPath = await invoke('data_path') || '';
  autostart = !!(await invoke('autostart_get'));
  const mq = window.matchMedia('(prefers-color-scheme: dark)');
  sysDark = mq.matches;
  if (appWin) { try { sysDark = (await appWin.theme()) === 'dark' || sysDark; } catch (e) {} appWin.onThemeChanged(({ payload }) => { sysDark = payload === 'dark'; applyTheme(); }); }
  mq.addEventListener('change', (ev) => { sysDark = ev.matches; applyTheme(); });
  applyTheme(); applyOpacity(); updateNow(); refresh();
  if (appWin) {
    await applyWindowMode(true);
    const auto = await invoke('started_autostart');
    if (!auto || cfg.widget || activeCount()) await showMain(!auto && !cfg.widget);
    TAURI.event.listen('tray-new', () => openEditor(0));
    TAURI.event.listen('tray-widget', async () => { cfg.widget = cfg.widget ? 0 : 1; await applyWindowMode(false); save(); render(); });
    let rt = 0; const onGeom = () => { clearTimeout(rt); rt = setTimeout(saveRect, 600); };
    appWin.onMoved(onGeom); appWin.onResized(onGeom);
  }
  if (activeCount()) remind(true);
  setInterval(tick, 15000);
}
init();
