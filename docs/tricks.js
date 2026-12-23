// What the pet gets up to in its small window, besides strolling and drawing. Each act is a
// generator that shows one moment at a time. The numbers after `on` are cells of its picture,
// as in firmware/src/pet/scene.cpp; everything else is in pixels.

const CELL = 3, TALL = 120, FLOOR = 6;   // the size of a cell, of the pet, and what is below it
const FRAMES = ["wave", "back", "turned1", "turned2", "turned3", "arms", "hang1", "hang2", "dizzy1", "dizzy2"];
const THINGS = ["cookie", "ball", "plane", "cup", "thought", "smoke", "note", "puff", "small_z", "big_z", "heart", "spark", "steam"];
const TRICKS = ["wave", "twirl", "somersault", "juggle", "dance", "ball", "plane", "sit", "peek", "vanish"];
const QUIET = ["tea", "dream", "doze", "sulk"];   // these don't move much, and stop when you come over
const IN_MOOD = {
  curious: ["ball", "plane", "peek", "tea", "dream"], daydreaming: ["dream", "tea"], wistful: ["dream", "tea"],
  sleepy: ["doze", "tea"], grumpy: ["sulk"], worried: ["tea"], startled: ["tea"], unwell: ["tea"],
};

const within = (value, least, most) => Math.min(Math.max(value, least), Math.max(least, most));
const wideNest = () => nest.window.innerWidth, highNest = () => nest.window.innerHeight;
const petTop = () => highNest() - FLOOR - TALL - nest.y;
const picture = (name) => new URL(`pictures/${name}.png`, location).href;

function frame(name) {
  const img = $("visitor").firstElementChild, src = picture(`${animal}/${name}`);
  if (img.src !== src) img.src = src;
}

function put(x, y = nest.y) {   // y is how far it is off the floor
  Object.assign(nest, { x, y });
  $("visitor").style.transition = "none";
  $("visitor").style.transform = `translate(${Math.round(x)}px, ${Math.round(-y)}px)`;
}

const facing = (way) => $("visitor").classList.toggle("left", way < 0);

function thing(name) {
  const img = nest.window.document.createElement("img");
  Object.assign(img, { src: picture(`things/${name}`), alt: "" });
  const at = (x, y, turned = false) => (img.style.transform = `translate(${Math.round(x)}px, ${Math.round(y)}px) scale(${turned ? -CELL : CELL}, ${CELL})`);
  const show = (visible) => (img.style.visibility = visible ? "visible" : "hidden");
  show(false);
  $("things").append(img);
  return {
    at: (...where) => (show(true), at(...where)),
    on: (x, y) => (show(true), at(nest.x + x * CELL, petTop() + y * CELL)),
    hide: () => show(false),
  };
}

function* during(seconds, each) {
  const from = nestTime();
  for (let t = 0; t < seconds; t = nestTime() - from) {
    each(t, t / seconds);
    yield;
  }
}

function* drop() {   // from wherever it is, to the floor
  for (let last = nestTime(), speed = 0; nest.y > 0; ) {
    yield;
    const now = nestTime(), passed = Math.min(now - last, 0.1);
    last = now;
    speed += 1100 * passed;
    put(nest.x, Math.max(nest.y - speed * passed, 0));
  }
  frame("happy");
  bounce();
  yield* during(0.5, () => {});
}

const ACTS = {
  *wave() {
    const spark = thing("spark");
    yield* during(2.4, (t) => {
      const up = Math.floor(t / 0.2) % 2;
      frame("wave");
      put(nest.x, up * CELL);
      up ? spark.on(38, 12) : spark.hide();
    });
  },
  *twirl() {
    yield* during(1.6, (t) => frame(Math.floor(t / 0.16) % 2 ? "back" : "happy"));
    yield* during(0.8, () => frame("arms"));
  },
  *somersault() {
    yield* during(1.1, (t, part) => {
      const turned = Math.floor(part * 4);
      frame(turned ? `turned${turned}` : "happy");
      put(nest.x, 60 * Math.sin(part * Math.PI));
    });
    put(nest.x, 0);
    yield* during(0.8, () => frame("arms"));
  },
  *juggle() {
    const cookies = [0, 1, 2].map(() => thing("cookie"));
    frame("arms");
    yield* during(5, (t) => cookies.forEach((cookie, i) => cookie.on(15 + 18 * Math.cos(t / 0.19 + i * 2.0944), 1 + 12 * Math.sin(t / 0.19 + i * 2.0944))));
  },
  *dance() {
    const from = nest.x, notes = [thing("note"), thing("note")];
    yield* during(5.4, (t) => {
      const beat = Math.floor(t / 0.3);
      frame(beat % 2 ? "arms" : "happy");
      put(from + [0, 9, 0, -9][beat % 4], (beat % 2) * 6);
      notes.forEach((note, i) => note.on(i ? 38 : -1, 12 - ((t * 5 + i * 6) % 14)));
    });
    put(from, 0);
  },
  *ball(thrown) {   // it runs after the ball, kicks it a few times, and holds it up
    const ball = thing("ball"), size = 12 * CELL, left = nest.x > wideNest() / 2 - TALL / 2;
    const b = (nest.act.ball = thrown ?? { x: left ? -size : wideNest(), y: highNest() - 110, along: left ? 130 : -130, down: 0, kicks: 2 + Math.floor(Math.random() * 3) });
    const from = nestTime();
    for (let last = from, kicked = 0; ; ) {
      const now = nestTime(), passed = Math.min(now - last, 0.1), floor = highNest() - FLOOR - size;
      last = now;
      b.down += 700 * passed;
      b.x += b.along * passed;
      b.y += b.down * passed;
      if (b.y >= floor) {
        b.y = floor;
        b.down = b.down > 90 ? -0.55 * b.down : 0;
        b.along *= 1 - Math.min(passed, 1);
      }
      if ((b.x < 0 && b.along < 0) || (b.x > wideNest() - size && b.along > 0)) b.along *= -0.7;
      ball.at(b.x, b.y);
      const far = within(b.x + size / 2 - TALL / 2, 0, wideNest() - TALL) - nest.x;
      if (Math.abs(far) > 6) facing(far);
      frame("happy");
      put(nest.x + Math.sign(far) * Math.min(Math.abs(far), 130 * passed), Math.abs(far) > 6 ? (Math.floor(now / 0.12) % 2) * CELL : 0);
      if (Math.abs(far) < 10 && b.y > floor - 24 && now - kicked > 0.6) {
        if (b.kicks-- <= 0) break;
        kicked = now;
        b.along = (b.x + size / 2 < wideNest() / 2 ? 1 : -1) * (150 + Math.random() * 80);
        b.down = -(260 + Math.random() * 120);
      }
      if (now - from > 12) break;   // it rolled somewhere the pet can't get to
      yield;
    }
    frame("arms");
    put(nest.x, 0);
    if (b.thrown) pleased();
    yield* during(1.1, () => ball.on(14, -11));
  },
  *plane() {   // out on the right, and back in from the left
    const plane = thing("plane"), high = petTop() + 8 * CELL;
    frame("wave");
    yield* during(0.6, () => plane.on(34, 8));
    frame("happy");
    const start = nest.x + 34 * CELL, out = (wideNest() + 20 - start) / 140;
    yield* during(out, (t) => plane.at(start + 140 * t, high - 70 * Math.sin((t / out) * 1.6)));
    plane.hide();
    yield* during(0.7, () => {});
    const back = nest.x + 13 * CELL + 60, from = petTop() - 90;
    yield* during(back / 140, (t, part) => plane.at(-60 + 140 * t, from + (petTop() - 9 * CELL - from) * part + 14 * Math.sin(t * 5)));
    frame("arms");
    yield* during(1, () => plane.on(13, -9));
  },
  *sit() {   // up on the edge of the window, with its legs over the side
    const edge = highNest() - FLOOR - TALL + 62;   // that high, only its lower half is in sight
    frame("arms");
    yield* during(0.5, (t, part) => put(nest.x, part * (highNest() + 20)));
    yield* during(0.7, () => {});
    const legs = (t) => frame(Math.floor(t / 0.4) % 2 ? "hang2" : "hang1");
    yield* during(0.3, (t, part) => (legs(0), put(nest.x, highNest() + 20 - part * (highNest() + 20 - edge))));
    yield* during(4, (t) => (legs(t), put(nest.x, edge)));
    yield* drop();
  },
  *peek() {   // round one side, and back from the other
    const right = nest.x > wideNest() / 2 - TALL / 2, away = right ? wideNest() + 10 : -TALL - 10, other = right ? -TALL - 10 : wideNest() + 10;
    const shown = right ? -TALL + 66 : wideNest() - 66, inside = right ? 20 : wideNest() - TALL - 20;
    const walk = (from, to, speed) => during(Math.abs(to - from) / speed, (t, part) => put(from + (to - from) * part, (Math.floor(t / 0.14) % 2) * CELL));
    facing(away - nest.x);
    yield* walk(nest.x, away, 110);
    yield* during(0.9, () => {});
    frame("playful");
    facing(inside - other);
    yield* walk(other, shown, 200);
    yield* during(1.4, () => put(shown, 0));
    yield* walk(shown, other, 200);
    yield* during(0.7, () => {});
    yield* walk(other, inside, 110);
    put(inside, 0);
  },
  *vanish() {
    const smoke = thing("smoke"), puff = () => during(0.6, (t) => smoke.on(2, 6 - Math.floor(t / 0.2)));
    yield* puff();
    smoke.hide();
    $("visitor").style.visibility = "hidden";
    yield* during(0.9, () => {});
    const most = wideNest() - TALL;
    put(nest.x > most / 2 ? Math.random() * most * 0.3 : most * (0.7 + Math.random() * 0.3));
    $("visitor").style.visibility = "";
    frame("arms");
    yield* puff();
    smoke.hide();
    yield* during(0.7, () => {});
  },
  *tea() {
    const cup = thing("cup"), steam = thing("steam");
    yield* during(9, (t) => {
      const sip = t % 3 > 2.1;
      frame(sip ? "happy" : "content");
      cup.on(14, sip ? 19 : 26);
      sip ? steam.hide() : steam.on(18, 23 - (Math.floor(t * 2) % 3));
    });
  },
  *dream() {
    const thought = thing("thought");
    if (nest.x < 48) facing(1), put(Math.min(48, wideNest() - TALL));   // room for the cloud
    frame("daydreaming");
    yield* during(7, (t) => thought.on(-14, -13 - (Math.floor(t) % 2)));
  },
  *doze() {
    const small = thing("small_z"), big = thing("big_z");
    frame("asleep");
    yield* during(10, (t) => {
      const step = Math.floor(t * 1.5) % 4;
      step ? small.on(34, 6 - step) : small.hide();
      step > 1 ? big.on(37, 2 - step) : big.hide();
    });
  },
  *sulk() {
    const puff = thing("puff");
    frame("back");
    yield* during(7, (t) => (t % 2 < 1 ? puff.on(36, 6 - Math.floor(t % 1 * 3)) : puff.hide()));
  },
  *land(dizzy) {   // let go in the air
    yield* drop();
    if (dizzy) {
      const from = nest.x, sparks = [0, 1, 2].map(() => thing("spark"));
      yield* during(2.6, (t) => {
        frame(Math.floor(t / 0.22) % 2 ? "dizzy2" : "dizzy1");
        put(from + 6 * Math.sin(t / 0.18), 0);
        sparks.forEach((spark, i) => spark.on(18 + 15 * Math.cos(t / 0.26 + i * 2.0944), 1 + 3 * Math.sin(t / 0.26 + i * 2.0944)));
      });
      put(from, 0);
    }
    pleased();
    const heart = thing("heart");
    frame("happy");
    yield* during(1.2, (t) => heart.on(35, 6 - Math.floor(t * 5)));
  },
};

const pleased = () => send({ pat: true }).catch(() => {});

function perform(name, how) {
  finish();
  put(within($("visitor").getBoundingClientRect().left, 0, wideNest() - TALL));   // wherever its walk had got to
  if (name !== "land") facing(1);
  nest.act = { name };
  nest.act.moments = ACTS[name](how);
  nest.film = nest.window.setInterval(film, 33);
  film();
}

function film() {
  const it = nest?.act;
  if (it?.moments.next().done && nest?.act === it) finish();
}

function finish() {   // also in the middle
  if (!nest?.act) return;
  nest.window.clearInterval(nest.film);
  nest.act = null;
  $("things").replaceChildren();
  $("visitor").style.visibility = "";
  put(within(nest.x, 0, wideNest() - TALL), 0);
  ownFace();
}

function actUp() {   // something it feels like, and hasn't just done
  let choice = IN_MOOD[pet.mood] ?? [...TRICKS, "tea", "dream"];
  if (calm()) choice = choice.filter((name) => QUIET.includes(name));
  const fresh = choice.filter((name) => !nest.done.includes(name));
  if (!choice.length) return;
  if (fresh.length) choice = fresh;
  const name = choice[Math.floor(Math.random() * choice.length)];
  nest.done = [...nest.done, name].slice(-6);
  perform(name);
}

// ---------------------------------------------------------------- your part in it

function throwBall(x, y) {
  if (pet?.hop !== 1 || $("visitor").hidden || nest.held || nest.pull || calm()) return;
  const ball = { x: x - 18, y: y - 18, along: x < wideNest() / 2 ? 60 : -60, down: 0, kicks: 0, thrown: true };
  if (nest.act?.ball) Object.assign(nest.act.ball, ball);
  else if (!nest.pen && (!nest.act || QUIET.includes(nest.act.name))) perform("ball", ball);
}

// Picked up with the cursor or a finger. It lands on its feet, but shaking makes it dizzy.
$("visitor").onpointerdown = (event) => {
  if (!nest || event.button !== 0) return;
  const left = $("visitor").getBoundingClientRect().left;
  nest.grip = { x: event.clientX, y: event.clientY, inX: event.clientX - left, inY: event.clientY - petTop(), way: 0, turns: 0, turned: event.clientX };
  $("visitor").setPointerCapture(event.pointerId);
};
$("visitor").onpointermove = (event) => {
  const grip = nest?.grip;
  if (!grip) return;
  if (!nest.held) {
    if (Math.hypot(event.clientX - grip.x, event.clientY - grip.y) < 8) return;   // only a click, so far
    endPull();
    finish();
    nest.window.clearInterval(nest.pen);
    nest.pen = null;
    nest.held = true;
    $("visitor").classList.remove("bounce");
  }
  const way = Math.sign(event.clientX - grip.turned);
  if (way !== grip.way && Math.abs(event.clientX - grip.turned) > 24) grip.turns += 1, grip.way = way, grip.turned = event.clientX;
  else if (way === grip.way) grip.turned = event.clientX;
  frame(Math.floor(nestTime() / 0.25) % 2 ? "hang2" : "hang1");
  put(within(event.clientX - grip.inX, 0, wideNest() - TALL), within(highNest() - FLOOR - TALL - (event.clientY - grip.inY), 0, highNest() - TALL));
};
$("visitor").onpointerup = $("visitor").onpointercancel = () => {
  if (!nest?.grip) return;
  const { turns } = nest.grip, held = nest.held;
  nest.grip = null;
  nest.held = false;
  if (!held) return;
  nest.dropped = nestTime();   // the click that follows isn't a pat
  if (!$("visitor").hidden) perform("land", turns >= 5);
};
