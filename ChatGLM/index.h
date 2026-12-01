#pragma once

inline constexpr char ChatPage[] = R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ESP32 ChatGLM</title>
<link rel="stylesheet" href="/chat.css">
<script src="/chat.js" defer></script>
</head>
<body>
  <header class="topbar">
    <div class="brand"><span class="mark" aria-hidden="true"></span><h1>ESP32 ChatGLM</h1></div>
    <div class="device"><span id="model"></span><span id="connection">Connecting</span></div>
  </header>
  <main>
    <div class="toolbar">
      <h2>Conversation</h2>
      <button class="quiet" type="button" id="clear" disabled>Clear conversation</button>
    </div>
    <section class="transcript" aria-label="Messages">
      <p id="empty">Start a conversation</p>
      <div id="history"></div>
    </section>
    <form id="chat">
      <label for="prompt">Message</label>
      <textarea id="prompt" rows="2" aria-describedby="bytes" required></textarea>
      <div class="composer-footer">
        <p id="status" role="status">Connecting to the device…</p>
        <span id="bytes"></span>
        <button class="primary" type="submit" id="send" disabled>Send <span aria-hidden="true">↑</span></button>
      </div>
    </form>
  </main>
  <dialog id="clear-dialog" aria-labelledby="clear-title" aria-describedby="clear-description">
    <h2 id="clear-title">Clear the conversation?</h2>
    <p id="clear-description">This removes the shared conversation from this device and all connected tabs.</p>
    <div class="dialog-actions">
      <button type="button" id="cancel" autofocus>Cancel</button>
      <button class="danger" type="button" id="confirm">Clear conversation</button>
    </div>
  </dialog>
</body>
</html>
)HTML";

inline constexpr char ChatStyle[] = R"CSS(
:root {
  color-scheme: light dark;
  font: 16px/1.5 system-ui, sans-serif;
  --canvas: #f4f5ee;
  --surface: #fffefa;
  --ink: #1d2d28;
  --muted: #53645d;
  --line: #d9e1d8;
  --accent: #215847;
  --accent-ink: #fff;
  --accent-soft: #e1eee4;
  --error: #a32e3f;
  --focus: #146c51;
}
@media (prefers-color-scheme: dark) {
  :root {
    --canvas: #121b17;
    --surface: #1b2721;
    --ink: #edf4ee;
    --muted: #b3c4bb;
    --line: #394b41;
    --accent: #a5e2c2;
    --accent-ink: #102c20;
    --accent-soft: #274637;
    --error: #ffb3bd;
    --focus: #a5e2c2;
  }
}
* { box-sizing: border-box; }
body { max-width: 62rem; margin: auto; padding: clamp(.85rem, 4vw, 2.7rem); color: var(--ink); background: var(--canvas); }
h1, h2, p { margin: 0; }
.topbar, .brand, .device, .toolbar, .composer-footer, .dialog-actions { display: flex; align-items: center; gap: .75rem; }
.topbar, .toolbar { justify-content: space-between; }
.topbar { margin-bottom: 1.35rem; flex-wrap: wrap; }
.brand h1 { font-size: clamp(1.25rem, 3vw, 1.7rem); font-weight: 720; letter-spacing: -.045em; }
.mark { display: grid; place-content: center; width: 2.35rem; height: 2.35rem; border-radius: .72rem; color: var(--accent-ink); background: var(--accent); }
.mark::before, .mark::after { content: ''; width: .95rem; height: .33rem; margin: .1rem; border: 1.5px solid currentColor; border-radius: .45rem; transform: rotate(-25deg); }
.mark::after { width: .68rem; justify-self: end; }
.device, .toolbar h2 { font-size: .85rem; }
#model, #bytes { font-family: ui-monospace, monospace; color: var(--muted); }
#connection { display: inline-flex; align-items: center; gap: .38rem; border: 1px solid var(--line); border-radius: 2rem; padding: .25rem .65rem; color: var(--muted); }
#connection::before { content: ''; width: .42rem; height: .42rem; border-radius: 50%; background: currentColor; }
#connection[data-online="true"] { color: var(--accent); background: var(--accent-soft); border-color: transparent; }
main { overflow: hidden; border: 1px solid var(--line); border-radius: 1.1rem; background: var(--surface); }
.toolbar, .transcript, form { padding-inline: clamp(.9rem, 3vw, 1.6rem); }
.toolbar { min-height: 3.55rem; border-bottom: 1px solid var(--line); }
.transcript { overflow: auto; min-height: min(15rem, 38vh); max-height: min(36rem, 58dvh); scrollbar-gutter: stable; overflow-anchor: none; }
#empty { padding-block: clamp(3rem, 14vh, 7rem); text-align: center; color: var(--muted); font-size: clamp(1rem, 3vw, 1.35rem); letter-spacing: -.025em; }
#history { display: grid; gap: 1.55rem; }
#history:not(:empty) { padding-block: 1.35rem; }
article { display: grid; gap: .9rem; }
.message { width: fit-content; max-width: min(100%, 70ch); min-width: 0; }
.message.user { justify-self: end; max-width: min(91%, 65ch); }
.speaker { display: block; margin-bottom: .3rem; font-size: .73rem; font-weight: 700; color: var(--muted); }
.user .speaker { text-align: right; }
.message p { padding: .72rem .9rem; white-space: pre-wrap; overflow-wrap: anywhere; border-radius: .8rem; border: 1px solid var(--line); }
.user p { border-color: transparent; background: var(--accent-soft); }
form { border-top: 1px solid var(--line); padding-block: .85rem; }
label { display: block; margin-bottom: .35rem; font-size: .78rem; font-weight: 700; }
textarea, button { color: inherit; font: inherit; }
textarea { display: block; width: 100%; max-height: 25vh; padding: .68rem .8rem; resize: vertical; border: 1px solid var(--line); border-radius: .65rem; background: var(--canvas); }
button { min-height: 2.55rem; border: 1px solid var(--line); border-radius: .62rem; padding: .4rem .85rem; background: var(--surface); font-size: .85rem; font-weight: 650; cursor: pointer; }
button:not(:disabled):hover { border-color: var(--accent); }
button:disabled { opacity: .47; cursor: default; }
button:focus-visible, textarea:focus-visible { outline: 2px solid var(--focus); outline-offset: 2px; }
.quiet { border-color: transparent; color: var(--muted); }
.primary { padding-inline: 1rem; color: var(--accent-ink); background: var(--accent); border-color: var(--accent); }
.primary span { margin-left: .2rem; }
.composer-footer { margin-top: .7rem; }
#status { flex: 1; color: var(--muted); font-size: .8rem; }
#bytes { font-size: .73rem; white-space: nowrap; }
#status.error, #bytes.error, .danger { color: var(--error); }
dialog { width: min(calc(100% - 2rem), 24rem); padding: 1.4rem; border: 1px solid var(--line); border-radius: 1rem; background: var(--surface); color: var(--ink); }
dialog::backdrop { background: rgb(9 27 19 / 55%); }
dialog h2 { font-size: 1.15rem; }
dialog p { margin-block: .55rem 1.15rem; color: var(--muted); }
.dialog-actions { justify-content: end; }
[hidden] { display: none !important; }
@media (max-width: 36rem) {
  .composer-footer { flex-wrap: wrap; }
  #status { flex: 0 0 100%; }
  #status:empty { display: none; }
  #bytes { margin-left: auto; }
}
)CSS";

inline constexpr char ChatScript[] = R"JS(
'use strict';

const form = document.querySelector('#chat');
const input = document.querySelector('#prompt');
const send = document.querySelector('#send');
const clear = document.querySelector('#clear');
const dialog = document.querySelector('#clear-dialog');
const connection = document.querySelector('#connection');
const model = document.querySelector('#model');
const transcript = document.querySelector('.transcript');
const historyList = document.querySelector('#history');
const empty = document.querySelector('#empty');
const feedback = document.querySelector('#status');
const bytes = document.querySelector('#bytes');
const encoder = new TextEncoder();

let state;
let activeReply;
let pollRequest;
let timer;
let online = false;
let submitting = false;
let notice = '';
let connectionError = '';

function busy(snapshot) {
  return ['chatting', 'recording', 'clearing'].includes(snapshot?.phase);
}

function refreshControls() {
  const size = encoder.encode(input.value.trim()).length;
  const limit = state?.promptLimit;
  const tooLarge = size > limit;
  const locked = !online || submitting || busy(state);
  clear.disabled = locked;
  send.disabled = locked || !size || tooLarge;
  bytes.textContent = limit ? `${size} / ${limit} B` : '';
  bytes.classList.toggle('error', tooLarge);
  input.setAttribute('aria-invalid', String(tooLarge));

  connection.dataset.online = String(online);
  connection.textContent = online ? 'Connected' : connectionError ? 'Offline' : 'Connecting';
  const phase = {
    recording: 'Recording and transcribing…', chatting: 'Generating a reply…', clearing: 'Clearing conversation…',
    ready: state?.action === 'clear' ? 'Conversation cleared.' : state?.truncated ? 'Reply reached the model token limit.' : '',
    error: state?.error + (state?.httpStatus ? ` (HTTP ${state.httpStatus})` : '')
  }[state?.phase];
  const status = connectionError || (submitting ? 'Sending request…' : notice ||
    (tooLarge ? 'The message exceeds the device byte limit.' : [phase, state?.warning].filter(Boolean).join(' ')));
  if (feedback.textContent !== status) feedback.textContent = status;
  feedback.classList.toggle('error', Boolean(connectionError || notice || tooLarge || state?.warning || state?.phase === 'error'));
}

function message(role, label, text) {
  const group = document.createElement('div');
  group.className = `message ${role}`;
  const speaker = document.createElement('span');
  speaker.className = 'speaker';
  speaker.textContent = label;
  const body = document.createElement('p');
  body.textContent = text;
  group.append(speaker, body);
  group.hidden = !text;
  return group;
}

function appendTurn(prompt, reply = '') {
  const turn = document.createElement('article');
  const answer = message('assistant', 'Assistant', reply);
  turn.append(message('user', 'You', prompt), answer);
  historyList.append(turn);
  if (historyList.childElementCount > 20) historyList.firstElementChild.remove();
  return answer;
}

function needsHistory(next) {
  if (next.conversation !== state?.conversation) return true;
  const gap = (next.id - state.id) >>> 0;
  return gap > 1 || (gap === 1 && busy(state));
}

function render(next) {
  const rebuild = needsHistory(next);
  const follow = rebuild || transcript.scrollHeight - transcript.clientHeight - transcript.scrollTop < 48;
  if (next.id !== state?.id || rebuild) activeReply = null;
  if (rebuild) {
    historyList.replaceChildren();
    for (const turn of next.turns) activeReply = appendTurn(turn.user, turn.assistant);
    if (!next.retained) activeReply = null;
  }
  if (next.prompt) {
    activeReply ??= appendTurn(next.prompt);
    activeReply.lastElementChild.textContent = next.reply;
    activeReply.hidden = !next.reply;
  }
  state = next;
  empty.hidden = historyList.childElementCount > 0;
  model.textContent = `${state.model} · ${state.mode}`;
  if (follow) transcript.scrollTop = transcript.scrollHeight;
}

async function getStatus(signal, revision) {
  const path = revision === undefined ? '/api/status' : `/api/status?after=${revision}`;
  const response = await fetch(path, {cache: 'no-store', signal});
  if (response.status === 204) return null;
  if (!response.ok) throw new Error(`Device status unavailable (HTTP ${response.status}).`);
  return response.json();
}

async function poll() {
  const request = new AbortController();
  pollRequest = request;
  const deadline = setTimeout(() => request.abort(), 6000);
  try {
    let next = await getStatus(request.signal, online ? state?.revision : undefined);
    if (next && needsHistory(next) && !Array.isArray(next.turns)) next = await getStatus(request.signal);
    if (pollRequest !== request) return;
    if (next) render(next);
    online = true;
    connectionError = '';
  } catch (error) {
    if (pollRequest !== request) return;
    online = false;
    connectionError = error.name === 'AbortError' ? 'The device did not respond in time.' : error.message;
  } finally {
    clearTimeout(deadline);
    if (pollRequest === request) {
      pollRequest = undefined;
      refreshControls();
      timer = setTimeout(poll, !online ? 2500 : busy(state) ? 550 : 1500);
    }
  }
}

async function submit(path, method, draft) {
  clearTimeout(timer);
  const previousPoll = pollRequest;
  pollRequest = undefined;
  previousPoll?.abort();
  submitting = true;
  notice = '';
  refreshControls();

  const request = new AbortController();
  const deadline = setTimeout(() => request.abort(), 6000);
  try {
    const response = await fetch(path, {
      method, cache: 'no-store', signal: request.signal,
      headers: {'X-ESP32-Chat': '1'}, body: draft?.trim()
    });
    if (response.status === 202) {
      if (input.value === draft) input.value = '';
    } else {
      notice = await response.text() || `Request rejected (HTTP ${response.status}).`;
    }
  } catch {
    notice = 'Request receipt could not be confirmed. Check the conversation before retrying.';
  } finally {
    clearTimeout(deadline);
    submitting = false;
    online = false;
    refreshControls();
    poll();
  }
}

input.addEventListener('input', () => { notice = ''; refreshControls(); });
input.addEventListener('keydown', event => {
  if (event.key === 'Enter' && (event.ctrlKey || event.metaKey) && !event.isComposing && !send.disabled) {
    event.preventDefault();
    form.requestSubmit();
  }
});
form.addEventListener('submit', event => {
  event.preventDefault();
  if (!send.disabled) submit('/api/chat', 'POST', input.value);
});
clear.addEventListener('click', () => dialog.showModal());
document.querySelector('#cancel').addEventListener('click', () => dialog.close());
document.querySelector('#confirm').addEventListener('click', () => {
  dialog.close();
  if (!clear.disabled) submit('/api/history', 'DELETE');
});

poll();
)JS";
