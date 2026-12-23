// Talks to the pet over Bluetooth, or a USB cable. Both carry lines of JSON.
// The pet keeps everything; this page only shows it and sends changes.
"use strict";

const SERVICE = "7e5a0001-6b1d-4c0e-9f43-2d1c8a5b0e11";
const TO_PET = "7e5a0002-6b1d-4c0e-9f43-2d1c8a5b0e11";
const FROM_PET = "7e5a0003-6b1d-4c0e-9f43-2d1c8a5b0e11";
const PACKET = 180;                  // bytes per Bluetooth write
const RETRY_SECONDS = [1, 2, 5, 10, 30];
const PAIRING_TIME = 60000;          // long enough to type the code

const $ = (id) => document.getElementById(id);
const wait = (ms) => new Promise((done) => setTimeout(done, ms));

let called = "Deskpet";              // until someone gives it a name
const say = (text) => text.replaceAll("%", () => called);

const MOODS = {
  content: "% is content",
  happy: "% is happy",
  excited: "% is thrilled to see you",
  playful: "% wants to play",
  mischievous: "% is up to something",
  curious: "% is curious",
  focused: "% is concentrating",
  proud: "% is proud",
  loving: "% adores you",
  sleepy: "% is getting sleepy",
  asleep: "% is asleep",
  daydreaming: "% is daydreaming",
  wistful: "% is having a quiet moment",
  grumpy: "% needs a moment",
  worried: "% is worried",
  startled: "Something startled %",
  unwell: "% feels unwell. Tap the pet to see why.",
};

const NATURES = {
  easygoing: "% is easygoing",
  cuddly: "All that petting has made % cuddly",
  cheeky: "All that play has made % cheeky",
  shy: "% is feeling a little shy. Slow strokes help",
};
const GIFTS = {
  twirl: "Twirl", "star ball": "Star ball", scarf: "Scarf", somersault: "Somersault", "paper plane": "Paper plane",
  "top hat": "Top hat", juggling: "Juggling treats", vanishing: "Vanishing in smoke", crown: "Crown",
};
const OUTFITS = [["", "Nothing"], ["scarf", "Scarf"], ["top hat", "Top hat"], ["crown", "Crown"]];   // in the pet's order

// ---------------------------------------------------------------- the two ways to reach the pet

// Joins packets back into lines.
function lineReader(onLine) {
  const decoder = new TextDecoder();
  let text = "";
  return (bytes) => {
    text += decoder.decode(bytes, { stream: true });
    const lines = text.split("\n");
    text = lines.pop();
    lines.forEach((line) => onLine(line.trim()));
  };
}

async function overBluetooth(onLine, onLost) {
  const device = await navigator.bluetooth.requestDevice({ filters: [{ services: [SERVICE] }] });
  let toPet;

  async function open() {
    const gatt = await device.gatt.connect();
    const service = await gatt.getPrimaryService(SERVICE);
    toPet = await service.getCharacteristic(TO_PET);
    const fromPet = await service.getCharacteristic(FROM_PET);
    const read = lineReader(onLine);
    fromPet.addEventListener("characteristicvaluechanged", (e) => read(e.target.value));
    await fromPet.startNotifications();
  }

  device.addEventListener("gattserverdisconnected", onLost);
  return {
    open,
    async write(bytes) {
      for (let i = 0; i < bytes.length; i += PACKET) await toPet.writeValueWithResponse(bytes.slice(i, i + PACKET));
    },
    close() {
      device.removeEventListener("gattserverdisconnected", onLost);
      device.gatt.disconnect();
    },
  };
}

async function overCable(onLine, onLost) {
  const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x1a86 }] });
  let reader, closing = false;
  return {
    async open() {
      await port.open({ baudRate: 115200 });
      await port.setSignals({ dataTerminalReady: false, requestToSend: false });
      await wait(2500);   // opening the port can restart the pet
      reader = port.readable.getReader();
      const read = lineReader(onLine);
      (async () => {
        try {
          for (;;) {
            const { value, done } = await reader.read();
            if (done) break;
            read(value);
          }
        } catch { /* unplugged */ }
        reader.releaseLock();
        await port.close().catch(() => {});
        if (!closing) onLost();
      })();
    },
    async write(bytes) {
      const writer = port.writable.getWriter();
      try {
        await writer.write(bytes);
      } finally {
        writer.releaseLock();
      }
    },
    close() {
      closing = true;
      reader?.cancel().catch(() => {});
    },
  };
}

// ---------------------------------------------------------------- the connection

let link = null;          // the open way to reach the pet, or null
let pet = null;           // what it last said about itself
let greeting = null;      // { done, fail } while waiting for the pet's first answer
let sending = Promise.resolve();

// The pet has no time zones: it gets local time as if it were UTC.
const localSeconds = (date = new Date()) => Math.floor(date.getTime() / 1000) - date.getTimezoneOffset() * 60;

function send(message) {
  const bytes = new TextEncoder().encode(JSON.stringify(message) + "\n");
  sending = sending.catch(() => {}).then(() => link?.write(bytes));   // one at a time, in order
  return sending;
}

function change(message) {
  problem("");
  send(message).catch(() => problem(say("That didn’t reach %. Try again in a moment.")));
}

function onLine(line) {
  if (!line.startsWith("{")) return;   // the pet's log, over the cable
  let message;
  try {
    message = JSON.parse(line);
  } catch {
    return;
  }
  if (message.error && !greeting) problem(message.error);   // before that, it is about something an earlier page left behind
  if (!message.pet) return;
  pet = message.pet;
  called = pet.name || "Deskpet";
  pet.focusEnds = pet.focus ? localSeconds() + pet.focus : 0;
  greeting?.done();
  show();
}

async function greet() {
  const answer = new Promise((done, fail) => (greeting = { done, fail }));
  const timer = setTimeout(() => greeting?.fail(new Error("no answer")), PAIRING_TIME);
  const hello = async () => {
    await link.open();
    await link.write(new TextEncoder().encode("\n"));   // ends anything an earlier page left half said
    await send({ hello: 1, time: localSeconds() });
  };
  try {
    await Promise.all([hello(), answer]);
  } finally {
    clearTimeout(timer);
    greeting = null;
  }
}

async function connect(way) {
  problem("");
  busy(say("Looking for %…"));
  try {
    link = await way(onLine, onLost);
    busy(say("Connecting. If a code is asked for, it’s on %’s screen."));
    await greet();
  } catch (error) {
    link?.close();
    link = pet = null;
    show();
    const cancelled = ["NotFoundError", "AbortError"].includes(error.name);   // closed the list, or pressed Disconnect
    if (!cancelled) problem(explain(error));
  }
}

function explain(error) {
  if (error.name === "SecurityError" || /auth|pair|encrypt|not permitted/i.test(error.message))
    return say("% only talks to paired computers. Follow the steps under “First time?”, then press Connect again.");
  if (error.name === "InvalidStateError") return "Something else is already using the cable. Close it and try again.";
  return say("Couldn’t reach %. Check that it is switched on and in the same room, then press Connect again.");
}

async function onLost() {
  if (greeting) return greeting.fail(new Error("connection lost"));   // whoever is connecting handles it
  const lost = link;
  pet = null;
  for (let i = 0; link === lost && link; i++) {
    busy(say("Lost %. Trying again…"));
    await wait(1000 * RETRY_SECONDS[Math.min(i, RETRY_SECONDS.length - 1)]);
    if (link !== lost) return;
    try {
      await greet();
      return;
    } catch { /* out of range or restarting: keep trying */ }
  }
}

// ---------------------------------------------------------------- the page

function problem(text) {
  $("problem").textContent = text;
  $("problem").hidden = !text;
}

function busy(text) {
  show();
  $("status").textContent = text;
  $("connect").disabled = $("cable").disabled = true;
  $("disconnect").hidden = !link;
}

const clock = (minutes) => `${String(Math.floor(minutes / 60)).padStart(2, "0")}:${String(minutes % 60).padStart(2, "0")}`;
const minutesOf = (value) => Number(value.slice(0, 2)) * 60 + Number(value.slice(3, 5));

function describe(reminder) {
  if (reminder.id === pet.due) return say("% is showing this now");
  const format = (options) => new Date(reminder.at * 1000).toLocaleString([], { timeZone: "UTC", ...options });
  const time = format({ hour: "2-digit", minute: "2-digit" });
  const days = Math.floor(reminder.at / 86400) - Math.floor(localSeconds() / 86400);
  let text = `${format({ weekday: "short", day: "numeric", month: "short" })}, ${time}`;
  if (days === 0) text = `Today, ${time}`;
  if (days === 1) text = `Tomorrow, ${time}`;
  if (reminder.repeat === 1) text = `Every day, ${time}`;
  if (reminder.repeat === 2) text = `Every weekday, ${time}`;
  return reminder.important ? `${text} · Important` : text;
}

function showReminder(reminder) {
  const item = document.createElement("li");
  item.classList.toggle("now", reminder.id === pet.due);
  const words = document.createElement("div");
  const when = document.createElement("small");
  when.textContent = describe(reminder);
  words.append(reminder.text, when);
  const remove = document.createElement("button");
  remove.textContent = "Remove";
  remove.setAttribute("aria-label", `Remove ${reminder.text}`);
  remove.onclick = () => change({ remove: reminder.id });
  item.append(words, remove);
  return item;
}

function showTask(task) {
  const item = document.createElement("li");
  const label = document.createElement("label");
  label.className = "check";
  const tick = document.createElement("input");
  tick.type = "checkbox";
  tick.checked = task.done;
  tick.onchange = () => change({ task: { id: task.id, done: tick.checked } });
  const words = document.createElement("span");
  words.textContent = task.text;
  words.classList.toggle("done", task.done);
  label.append(tick, words);
  const remove = document.createElement("button");
  remove.textContent = "Remove";
  remove.setAttribute("aria-label", `Remove ${task.text}`);
  remove.onclick = () => change({ removeTask: task.id });
  item.append(label, remove);
  return item;
}

function showGrowth(growth) {
  $("growth").hidden = !growth;   // it didn't grow before version 0.4
  if (!growth) return;
  const { days, next, nature, wearing, gifts } = growth;
  $("together").textContent = `${days <= 1 ? "Your first day together" : `${days} days together`}. ${say(NATURES[nature] ?? NATURES.easygoing)}.`;
  $("gifts").replaceChildren(...gifts.map((gift) => {
    const item = document.createElement("li");
    item.textContent = GIFTS[gift] ?? gift;
    return item;
  }));
  const waiting = next ? `Something new within ${next === 1 ? "a day" : `${next} days`}, even if you’re busy.` : say("% has learned everything there is to learn.");
  $("next").textContent = waiting;
  const mine = OUTFITS.map(([gift, name], i) => ({ gift, name, i })).filter(({ gift }) => !gift || gifts.includes(gift));
  $("wardrobe").hidden = mine.length < 2;
  if (document.activeElement === $("wearing")) return;
  $("wearing").replaceChildren(...mine.map(({ name, i }) => new Option(name, i)));
  $("wearing").value = wearing;
}

function showName() {
  document.title = called;
  document.querySelectorAll(".name").forEach((place) => (place.textContent = called));
  $("naming").hidden = pet?.name !== "";      // only while it has none
  $("rename").hidden = !pet?.name;            // it couldn't be named before version 0.16
  if (document.activeElement !== $("newName")) $("newName").value = pet?.name ?? "";
}

function showFocus() {
  $("focus").hidden = pet.focus === undefined;   // it couldn't focus before version 0.13
  const on = pet.focusEnds > localSeconds();
  $("startFocus").hidden = on;
  $("endFocus").hidden = !on;
  const until = new Date(pet.focusEnds * 1000).toLocaleTimeString([], { timeZone: "UTC", hour: "2-digit", minute: "2-digit" });
  $("focusing").textContent = on
    ? say(`% is working beside you until ${until}.`)
    : say("% keeps the time, and holds back everything but important reminders. Finishing earns a treat.");
}

function show() {
  const on = Boolean(pet);
  showName();
  $("connected").hidden = !on;
  $("help").hidden = on;
  $("connect").hidden = on;
  $("connect").disabled = $("cable").disabled = false;
  $("disconnect").hidden = !on;
  $("status").textContent = on ? say(MOODS[pet.mood] ?? "Connected") : "Not connected";
  $("portrait").src = `pictures/${on && MOODS[pet.mood] ? pet.mood : on ? "content" : "asleep"}.png`;
  if (!on) return;

  $("reminders").replaceChildren(...pet.reminders.map(showReminder));
  $("none").hidden = pet.reminders.length > 0;
  const tasks = pet.tasks ?? [];   // it had no tasks or alarm before version 0.3
  $("today").hidden = !pet.tasks;
  $("tasks").replaceChildren(...tasks.map(showTask));
  $("noTasks").hidden = tasks.length > 0;
  $("treats").textContent = pet.treats ? say(`%’s treat jar holds ${pet.treats}. Tap it in the Playroom to give one.`) : "";
  showGrowth(pet.growth);
  showFocus();
  const { brightness, led, saver, quietFrom, quietTo, alarm = -1, forward, volume, signs } = pet.set;
  const values = { brightness, quietFrom: clock(quietFrom), quietTo: clock(quietTo) };
  for (const [id, value] of Object.entries(values)) if (document.activeElement !== $(id)) $(id).value = value;
  $("alarmOn").checked = alarm >= 0;
  $("alarm").disabled = alarm < 0;
  if (alarm >= 0 && document.activeElement !== $("alarm")) $("alarm").value = clock(alarm);
  $("volumeLabel").hidden = $("soundHelp").hidden = volume === undefined;   // it was silent before version 0.6
  if (volume !== undefined && document.activeElement !== $("volume")) $("volume").value = volume;
  showVolume();
  $("forwardLabel").hidden = forward === undefined;
  if (forward !== undefined && document.activeElement !== $("forward")) $("forward").value = forward;
  $("led").checked = led;
  $("signs").checked = Boolean(signs);
  $("signsLabel").hidden = $("signsHelp").hidden = signs === undefined;
  $("saver").checked = saver;
  $("brightnessShown").textContent = `${$("brightness").value}%`;
}

// The pet's font has plain letters only.
const plain = (text) =>
  text.normalize("NFKD").replace(/[‘’]/g, "'").replace(/[“”]/g, '"').replace(/[–—]/g, "-").replace(/[^ -~]/g, "").replace(/\s+/g, " ").trim();

function firstTime(day, time, repeat) {
  let at = Date.parse(`${day}T${time}Z`) / 1000;
  const weekend = () => [0, 6].includes(new Date(at * 1000).getUTCDay());
  while (repeat && (at <= localSeconds() || (repeat === 2 && weekend()))) at += 86400;
  return at;
}

function suggestTime() {   // the next whole hour
  const next = new Date((Math.floor(localSeconds() / 3600) + 1) * 3600000).toISOString();
  $("day").value = next.slice(0, 10);
  $("time").value = next.slice(11, 16);
}

$("add").onsubmit = (event) => {
  event.preventDefault();
  const text = plain($("text").value);
  const repeat = Number($("repeat").value);
  const at = firstTime($("day").value, $("time").value, repeat);
  if (!text) return problem(say("% can only read plain letters and numbers. Try different words."));
  if (at <= localSeconds()) return problem("That time has already passed.");
  change({ add: { text, at, repeat, important: $("important").checked } });
  $("add").reset();
  suggestTime();
  $("text").focus();
};

$("addTask").onsubmit = (event) => {
  event.preventDefault();
  const text = plain($("task").value);
  if (!text) return problem(say("% can only read plain letters and numbers. Try different words."));
  change({ task: { text } });
  $("task").value = "";
  $("task").focus();
};

for (const [form, field] of [["firstNaming", "firstName"], ["rename", "newName"]]) {
  $(form).onsubmit = (event) => {
    event.preventDefault();
    const name = plain($(field).value).slice(0, 12).trim();
    if (!name) return problem("The screen can only show plain letters and numbers. Try a different name.");
    $(field).blur();
    change({ name });
  };
}

$("startFocus").onsubmit = (event) => {
  event.preventDefault();
  change({ focus: Number($("focusFor").value) });
};
$("endFocus").onclick = () => change({ focus: 0 });

$("alarmOn").onchange = () => change({ set: { alarm: $("alarmOn").checked ? minutesOf($("alarm").value || "07:00") : -1 } });
$("alarm").onchange = () => $("alarm").value && change({ set: { alarm: minutesOf($("alarm").value) } });
$("wearing").onchange = () => change({ wear: Number($("wearing").value) });
$("wardrobe").onsubmit = (event) => event.preventDefault();
$("forward").onchange = () => change({ set: { forward: Number($("forward").value) } });
const showVolume = () => ($("volumeShown").textContent = Number($("volume").value) ? `${$("volume").value}%` : "Off");
$("volume").oninput = showVolume;
$("volume").onchange = () => change({ set: { volume: Number($("volume").value) } });
$("brightness").oninput = () => ($("brightnessShown").textContent = `${$("brightness").value}%`);
$("brightness").onchange = () => change({ set: { brightness: Number($("brightness").value) } });
for (const id of ["led", "saver", "signs"]) $(id).onchange = () => change({ set: { [id]: $(id).checked } });
for (const id of ["quietFrom", "quietTo"]) $(id).onchange = () => $(id).value && change({ set: { [id]: minutesOf($(id).value) } });

$("connect").onclick = async () => {
  if (!(await navigator.bluetooth.getAvailability())) return problem("Bluetooth is switched off on this computer.");
  connect(overBluetooth);
};
$("cable").onclick = () => connect(overCable);
$("disconnect").onclick = () => {
  greeting?.fail(new DOMException("stopped", "AbortError"));
  link?.close();
  link = pet = null;
  problem("");
  show();
};

suggestTime();
if (!navigator.bluetooth) {
  $("connect").hidden = true;
  problem("This browser can’t use Bluetooth. Open this page in Chrome or Edge on a computer, or Chrome on Android.");
}
$("cable").hidden = !navigator.serial;
setInterval(() => pet && send({ time: localSeconds() }).catch(() => {}), 3600000);   // keeps the clock right
setInterval(() => pet && show(), 60000);                                             // keeps "today" right
