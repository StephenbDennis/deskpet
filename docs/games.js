// The games on the page: a place to hide in for hide and seek, and cursor tag.

// ---------------------------------------------------------------- hide and seek

let peeking = null;   // the card it hides behind

function hidePeeker() {
  peeking = null;
  $("peeker").hidden = true;
}

function showPeeker() {   // its ears show in the gap above a card
  if (!peeking) {
    const cards = [...document.querySelectorAll("#connected > section:not([hidden])")].slice(1);
    peeking = cards[Math.floor(Math.random() * cards.length)];
    const room = peeking.offsetWidth - 80;
    $("peeker").style.left = `${peeking.offsetLeft + Math.round(room * (0.1 + 0.8 * Math.random()))}px`;
  }
  $("peeker").hidden = false;
  $("peeker").style.top = `${peeking.offsetTop - 20}px`;
}

$("peeker").onclick = () => {
  hidePeeker();
  change({ found: true });
};
addEventListener("resize", () => peeking && showPeeker());

function showGames() {
  $("play").hidden = pet.hiding === undefined;   // it knew neither game before version 0.18
  if (pet.hiding === 2 && document.visibilityState === "visible") {
    if (!peeking) send({ hosting: true }).catch(() => {});
    showPeeker();
  } else {
    hidePeeker();
  }
  if (!tag) showTagResult();
}

// ---------------------------------------------------------------- cursor tag

const SIZE = 80, REACH = 30, AWAY = 6;   // pixels, pixels, and the seconds you may leave the field for
const NOT_NOW = {
  asleep: "% is asleep. Try again in the morning.", focused: "% is concentrating. Try again after the session.",
  unwell: "% feels unwell. Tap the pet to see why.", grumpy: "% needs a moment first.",
};
let tag = null;      // the game going on
let lastTag = null;  // how long the last one took

function showTagResult() {
  const seconds = (n) => (n === 1 ? "1 second" : `${n} seconds`);
  const best = pet.tag ? ` Your best is ${seconds(pet.tag)}.` : "";
  $("tagResult").textContent = NOT_NOW[pet.mood] ? say(NOT_NOW[pet.mood]) : lastTag === null ? best.trim() : `Caught after ${seconds(lastTag)}.${best}`;
  $("startTag").disabled = Boolean(NOT_NOW[pet.mood]) || Boolean(pet.hiding);
}

function place(x, y, left) {
  $("chaser").style.transform = `translate(${Math.round(x - SIZE / 2)}px, ${Math.round(y - SIZE / 2)}px)${left ? " scaleX(-1)" : ""}`;
}

// How the pet hunts. It only sees positions and time, in pixels and seconds.
class Hunter {
  constructor(width, height) {
    Object.assign(this, { width, height, x: SIZE / 2, y: height / 2, time: 0, doing: "run", until: 2.5, dx: 1, dy: 0 });
  }
  get speed() { return Math.min(90 + this.time * 6, 330); }

  step(seconds, target) {   // returns true once it has caught the target
    this.time += seconds;
    const gapX = target.x - this.x, gapY = target.y - this.y, gap = Math.hypot(gapX, gapY) || 1;
    if (this.time >= this.until) {
      if (this.doing === "run") {                  // crouches,
        this.doing = "crouch";
        this.until = this.time + Math.max(0.6 - this.time / 150, 0.3);
      } else if (this.doing === "crouch") {        // leaps to where the target is now,
        this.doing = "leap";
        this.until = this.time + 0.35;
        [this.dx, this.dy] = [gapX / gap, gapY / gap];
      } else if (this.doing === "leap") {          // and gets its breath back
        this.doing = "rest";
        this.until = this.time + 0.5;
      } else {
        this.doing = "run";
        this.until = this.time + 1.5 + Math.random() * 2;
      }
    }
    if (this.doing === "run") [this.dx, this.dy] = [gapX / gap, gapY / gap];
    const speed = this.doing === "run" ? this.speed : this.doing === "leap" ? 260 + this.speed * 1.5 : 0;
    const move = this.doing === "run" ? Math.min(speed * seconds, gap) : speed * seconds;
    this.x = Math.min(Math.max(this.x + this.dx * move, SIZE / 2), this.width - SIZE / 2);
    this.y = Math.min(Math.max(this.y + this.dy * move, SIZE / 2), this.height - SIZE / 2);
    return Math.hypot(target.x - this.x, target.y - this.y) < REACH;
  }
}

function startTag(event) {
  const field = $("field").getBoundingClientRect();
  tag = { hunter: new Hunter(field.width, field.height), target: null, last: null, away: 0 };
  follow(event);
  lastTag = null;
  $("startTag").hidden = true;
  $("field").classList.add("on");
  $("tagResult").textContent = "Run!";
  send({ tag: true }).catch(() => {});
  requestAnimationFrame(playTag);
}

function stopTag(caught = false) {
  if (!tag) return;
  const seconds = Math.floor(tag.hunter.time);
  tag = null;
  $("startTag").hidden = false;
  $("field").classList.remove("on");
  pose($("chaser"), caught ? "happy" : "playful");
  if (!caught) return pet && showTagResult();
  lastTag = seconds;
  pet.tag = Math.max(pet.tag, seconds);
  showTagResult();
  change({ tagged: seconds });
}

function playTag(now) {
  if (!tag) return;
  const seconds = Math.min((now - (tag.last ?? now)) / 1000, 0.05);
  tag.last = now;
  const { hunter, target } = tag;
  if (!target) {   // it waits for you to come back, though not for ever
    tag.away += seconds;
    if (tag.away >= AWAY) return stopTag();
    pose($("chaser"), "curious");
    $("tagResult").textContent = "Come back into the field to play on.";
  } else {
    if (tag.away) $("tagResult").textContent = "Run!";
    tag.away = 0;
    if (hunter.step(seconds, target)) return place(hunter.x, hunter.y, hunter.dx < 0), stopTag(true);
    pose($("chaser"), hunter.doing === "crouch" ? "mischievous" : hunter.doing === "rest" ? "content" : "playful");
    place(hunter.x, hunter.y + (hunter.doing === "crouch" ? 4 : 0), hunter.dx < 0);
  }
  requestAnimationFrame(playTag);
}

function follow(event) {
  if (!tag) return;
  const field = $("field").getBoundingClientRect(), x = event.clientX - field.left, y = event.clientY - field.top;
  tag.target = x >= 0 && y >= 0 && x <= field.width && y <= field.height ? { x, y } : null;
}

$("startTag").onclick = startTag;
addEventListener("pointermove", follow);
$("field").addEventListener("pointerdown", follow);
addEventListener("keydown", (event) => event.key === "Escape" && stopTag());
document.addEventListener("visibilitychange", () => document.hidden && stopTag());
