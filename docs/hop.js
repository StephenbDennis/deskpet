// A small window that stays on top of the others, for the pet to visit. Only the pet
// draws there. Timers belong to that window, because Chrome slows down hidden pages.

const WIDE = 52, HIGH = 56, SHELVES = [3, 21, 39];   // the paper, in cells, and where drawings start
const SOMETIMES = 6 * 60;                             // seconds between drawings
const SKETCHES = [
  { c: "#e2506f", d: "#f9c4d4", rows: ["_cc___cc_", "cddc_cccc", "cdccccccc", "ccccccccc", "_ccccccc_", "__ccccc__", "___ccc___", "____c____"] },
  { c: "#f49ac0", d: "#ffd45e", e: "#62b35c", rows: ["___cc____", "_cccccc__", "_ccddcc__", "_ccddcc__", "_cccccc__", "___cc____", "___e__e__", "___e_e___", "___ee____", "___e_____"] },
  { c: "#ffd45e", d: "#f0a63c", rows: ["d___d___d", "_d_ccc_d_", "__ccccc__", "_ccccccc_", "dcccccccd", "_ccccccc_", "__ccccc__", "_d_ccc_d_", "d___d___d"] },
  { c: "#fdfaf2", d: "#7a4a2e", e: "#b9c6d2", rows: ["__e__e___", "_e__e____", "__e__e___", "ccccccc__", "cdddddccc", "ccccccc_c", "ccccccccc", "_ccccc___"] },
  { c: "#5a8fd6", d: "#3a261c", rows: ["__ccc____", "_ccccc__c", "ccdcccccc", "ccccccccc", "_ccccc__c", "__ccc____"] },
  { c: "#e2506f", d: "#fdf3e3", rows: ["__ccccc__", "_cdccccc_", "ccccccdcc", "cdcccdccc", "ccccccccc", "___ddd___", "___ddd___", "__ddddd__"] },
  { c: "#7a5cc0", d: "#ffd45e", rows: ["____c____", "____cc___", "____ccc__", "____cccc_", "____c____", "ddddddddd", "_ddddddd_", "__ddddd__"] },
  { c: "#ffd45e", rows: ["____c____", "____c____", "___ccc___", "ccccccccc", "_ccccccc_", "__ccccc__", "_ccc_ccc_", "_c_____c_"] },
];

let lastSketch = -1;

const calm = () => matchMedia("(prefers-reduced-motion: reduce)").matches;
const canHop = "documentPictureInPicture" in window;

function showHop() {
  $("hop").hidden = !canHop || pet.hop === undefined;   // the pet stayed at home before version 0.19
  $("startHop").hidden = Boolean(nest);
  $("endHop").hidden = !nest;
  if (!nest) return;
  if (pet.hop) nest.expected = true;
  else if (nest.expected && nestTime() > 2) return nest.window.close();     // somebody called it home; sooner, it is late news of the window before
  const here = pet.hop === 1, due = pet.reminders.find((r) => r.id === pet.due);
  const arrives = here && $("visitor").hidden;
  $("visitor").hidden = !here;
  if (!here) letGoOfIt();
  else if (!nest.act && !nest.held) ownFace();
  if (arrives && !IN_MOOD[pet.mood] && !calm()) perform("wave");
  $("nestNote").textContent = here ? "" : pet.tagging ? say("% is playing cursor tag.") : due ? say(`% went home to tell you: ${due.text}`) : pet.mood === "asleep" ? say("% went home to sleep.")
    : pet.mood === "focused" ? say("% is concentrating at its Desk.") : say("% is busy at home, and will be back soon.");
}

function ownFace() {
  pose($("visitor").firstElementChild, nest.pull ? "mischievous" : MOODS[pet?.mood] ? pet.mood : "content");
}

function letGoOfIt() {   // it isn't here any more
  if (nest.held) put(nest.x, 0);
  nest.grip = null;
  nest.held = false;
  finish();
}

function showLostHop() {   // the connection is gone, for now
  if (!nest) return;
  $("visitor").hidden = true;
  letGoOfIt();
  $("nestNote").textContent = say("% can’t be reached right now.");
}

async function startHop() {
  if (nest) return;
  let opened;
  try {
    opened = await documentPictureInPicture.requestWindow({ width: 260, height: 280 });
  } catch {
    return problem("The browser didn’t allow the small window. Try again.");
  }
  const style = opened.document.createElement("link");
  Object.assign(style, { rel: "stylesheet", href: new URL("style.css", location).href });
  opened.document.head.append(style);
  opened.document.title = called;
  opened.document.body.append($("nest"));   // after this, $() no longer finds what is inside, so it looks there too
  nest = { window: opened, x: 0, y: 0, act: null, done: ["wave"], lively: 12, held: false, grip: null, dropped: -1, expected: false, sketches: [], next: opened.performance.now() / 1000 + 40, cursor: null, pull: null, rested: 0 };
  nest.ready = [...FRAMES.map((name) => `${animal}/${name}`), ...THINGS.map((name) => `things/${name}`)].map((name) => Object.assign(new Image(), { src: picture(name) }));   // so that none is missing at first
  $("visitor").hidden = true;
  put(0, 0);
  $("nest").hidden = false;
  opened.addEventListener("pagehide", endHop);
  nest.beat = opened.setInterval(() => send({ hopping: true }).catch(() => {}), 30000);
  nest.life = opened.setTimeout(live, 1500);
  nest.game = opened.setInterval(playWithCursor, 100);
  for (const type of ["pointermove", "pointerdown", "pointerup"]) opened.document.addEventListener(type, seeCursor);
  opened.document.documentElement.addEventListener("pointerleave", loseCursor);
  change({ hop: true });
  showHop();
}

function endHop() {
  if (!nest) return;
  loseCursor();
  letGoOfIt();
  const { window: old, beat, life, pen, game } = nest;
  old.clearInterval(beat), old.clearTimeout(life), old.clearInterval(pen), old.clearInterval(game);
  const inside = $("nest");
  nest = null;
  inside.hidden = true;
  document.body.append(inside);
  wipe();
  send({ hop: false }).catch(() => {});
  if (pet) showHop();
}

// ---------------------------------------------------------------- what it does there

function live() {
  if (!nest) return;
  const now = nestTime();
  if (pet?.hop === 1 && !$("visitor").hidden && !nest.pull && !nest.act && !nest.held && !comesOver(now)) {
    if (now >= nest.next) sketch();
    else if (now >= nest.lively && !nest.pen) {
      actUp();
      nest.lively = now + 14 + Math.random() * 14;
    }
    else if (!nest.pen && Math.random() < 0.6) stroll(Math.random());
    else if (!nest.pen && Math.random() < 0.4) bounce();
  }
  nest.life = nest.window.setTimeout(live, 3000 + Math.random() * 5000);
}

function stroll(part) {   // to somewhere between the left (0) and the right (1)
  return walkTo(Math.round((nest.window.innerWidth - 120) * part), 45, 12);
}

function walkTo(x, speed, least) {   // in pixels, and pixels a second
  const far = Math.abs(x - nest.x), left = Math.abs(x - $("visitor").getBoundingClientRect().left), seconds = calm() ? 0 : left / speed;
  if (far < least) return 0;
  $("visitor").style.transition = `transform ${seconds}s linear`;
  $("visitor").style.transform = `translate(${x}px, 0)`;
  $("visitor").classList.toggle("left", x < nest.x);
  nest.x = x;
  return seconds;
}

function bounce() {
  if (calm()) return;
  $("visitor").classList.remove("bounce");
  void $("visitor").offsetWidth;   // so that it can start again
  $("visitor").classList.add("bounce");
}

function sketch() {   // walks over, and draws one cell after another
  nest.next = nestTime() + SOMETIMES;
  const taken = nest.sketches.map((s) => s.shelf), free = [0, 1, 2].filter((s) => !taken.includes(s));
  const shelf = free.length ? free[Math.floor(Math.random() * free.length)] : nest.sketches.shift().shelf;   // the oldest makes room
  let kind;
  do kind = Math.floor(Math.random() * SKETCHES.length);
  while (kind === lastSketch);
  lastSketch = kind;
  const it = { shelf, kind, x: SHELVES[shelf] + Math.floor(Math.random() * 3), y: 2 + Math.floor(Math.random() * 12), cells: 0 };
  nest.sketches.push(it);
  const walk = stroll(shelf / 2);
  nest.pen = nest.window.setInterval(() => {
    if (!nest.sketches.includes(it) || ++it.cells > 100) nest.window.clearInterval(nest.pen), (nest.pen = null);
    redraw();
  }, 90);
  return walk;
}

function redraw() {
  const g = $("sketches").getContext("2d");
  g.clearRect(0, 0, WIDE, HIGH);
  for (const { kind, x, y, cells } of nest.sketches) {
    const colours = SKETCHES[kind];
    [...colours.rows.join("")].slice(0, cells).forEach((c, i) => {
      if (c === "_") return;
      g.fillStyle = colours[c];
      g.fillRect(x + (i % 9), y + Math.floor(i / 9), 1, 1);
    });
  }
}

function wipe() {
  $("sketches").getContext("2d").clearRect(0, 0, WIDE, HIGH);
}

$("sketches").onclick = (event) => {   // found one: it comes off the wall
  const box = $("sketches").getBoundingClientRect(), x = ((event.clientX - box.left) / box.width) * WIDE, y = ((event.clientY - box.top) / box.height) * HIGH;
  const hit = nest.sketches.findLast((s) => x >= s.x - 1 && x < s.x + 10 && y >= s.y - 1 && y < s.y + 11);
  if (!hit) return throwBall(event.clientX, event.clientY);
  nest.sketches = nest.sketches.filter((s) => s !== hit);
  redraw();
  bounce();
  send({ pat: true }).catch(() => {});
};
$("visitor").onclick = () => {
  if (nestTime() - nest.dropped < 0.3) return;
  bounce();
  send({ pat: true }).catch(() => {});
};

// ---------------------------------------------------------------- your cursor in its window
//
// The pet is also the computer's mouse, so it can really pull the cursor. It can't see
// where the cursor is, though, and this window can. So the pet only moves it while this
// says how far it is to a spot in here, and lets go as soon as the cursor leaves.

const PULL = 2.5, EDGE = 50;   // the longest it pulls, in seconds, and how far it stays from the edges

const nestTime = () => nest.window.performance.now() / 1000;
const comesOver = (now) => nest.cursor && now - nest.cursor.moved < 2;   // one that lies still is left alone

function seeCursor(event) {
  if (!nest || event.pointerType !== "mouse") return;   // a finger isn't the cursor
  const now = nestTime();
  nest.cursor = { x: event.clientX, y: event.clientY, since: nest.cursor?.since ?? now, moved: event.type === "pointermove" ? now : nest.cursor?.moved ?? 0, held: event.buttons !== 0 };
  if (nest.cursor.held) endPull();
}

function loseCursor() {
  endPull();
  if (nest) nest.cursor = null;
}

function playWithCursor() {
  const now = nestTime(), c = nest.cursor;
  if (!c || pet?.hop !== 1 || $("visitor").hidden || !link) return endPull();
  if (nest.pull) return pullOn(now, c);
  if (nest.pen || nest.held || nest.grip || !comesOver(now)) return;
  if (nest.act && !QUIET.includes(nest.act.name)) return;   // it finishes its trick first
  finish();
  const beside = Math.min(Math.max(c.x - 60, 0), nest.window.innerWidth - 120);
  walkTo(Math.round(beside), 90, 16);
  const there = Math.abs($("visitor").getBoundingClientRect().left - beside) < 24;
  if (there && !c.held && !calm() && now - c.since > 3 && now - c.moved < 1 && now > nest.rested) startPull(now, c);
}

function startPull(now, c) {
  const { innerWidth: wide, innerHeight: high } = nest.window, inside = (v, size) => Math.min(Math.max(v, EDGE), size - EDGE);
  const x = inside(c.x + (c.x < wide / 2 ? 100 : -100), wide), y = inside(c.y + Math.random() * 80 - 40, high);
  nest.pull = { x, y, since: now, least: Math.hypot(x - c.x, y - c.y), sending: false };
  pose($("visitor").firstElementChild, "mischievous");
  pullOn(now, c);
}

function pullOn(now, c) {
  const p = nest.pull, x = p.x - c.x, y = p.y - c.y, far = Math.hypot(x, y);
  if (far > p.least + 30) {   // you pulled harder
    endPull();
    bounce();
    return send({ pat: true }).catch(() => {});
  }
  if (c.moved < p.since && now - p.since > 1) return endPull(60);   // it can't get hold of it, so this is another computer
  if (far < 8 || now - p.since > PULL) return endPull();
  p.least = Math.min(p.least, far);
  walkTo(Math.round(Math.min(Math.max(c.x - 60, 0), nest.window.innerWidth - 120)), 140, 4);
  if (p.sending) return;      // the last one is still on its way
  p.sending = true;
  send({ pull: [Math.round(x), Math.round(y)] }).catch(() => {}).finally(() => (p.sending = false));
}

function endPull(rest = 10 + Math.random() * 10) {
  if (!nest?.pull) return;
  nest.pull = null;
  nest.rested = nestTime() + rest;
  send({ pull: false }).catch(() => {});
  if (pet) showHop();
}

$("startHop").onclick = startHop;
$("endHop").onclick = () => nest?.window.close();
