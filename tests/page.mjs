// Opens the web page in Chrome and has it talk to the real pet program, running
// on this PC. Only the radio (or cable) between them is pretend.
//
// Run:  cd firmware && pio run -e sim-pet && node ../tests/page.mjs
// (or name another build of the pet program as the first argument)
import { spawn } from "node:child_process";
import { createServer } from "node:http";
import { mkdtempSync, readFileSync, writeFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { extname, join, normalize } from "node:path";

const ROOT = new URL("..", import.meta.url).pathname, SHOTS = join(ROOT, "firmware/preview/page");
import { mkdirSync } from "node:fs";
mkdirSync(SHOTS, { recursive: true });
const wait = (ms) => new Promise((done) => setTimeout(done, ms));
let failed = 0;
const FOLDER = "/deskpet/";
const expect = (ok, what) => (console.log(`${ok ? "PASS" : "FAIL"}  ${what}`), ok || failed++);

const TYPES = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".png": "image/png", ".json": "application/json" };
const server = createServer((request, response) => {
  const asked = normalize(new URL(request.url, "http://x").pathname);
  if (!asked.startsWith(FOLDER)) return response.writeHead(404).end();   // GitHub Pages serves it from a folder
  const path = asked.slice(FOLDER.length - 1).replace(/\/$/, "/index.html");
  try {
    const body = readFileSync(join(ROOT, "docs", path));
    response.writeHead(200, { "Content-Type": TYPES[extname(path)] ?? "application/octet-stream" }).end(body);
  } catch {
    response.writeHead(404).end();
  }
}).listen(0, "127.0.0.1");
await new Promise((done) => server.once("listening", done));
const SITE = `http://127.0.0.1:${server.address().port}${FOLDER}`;

const profile = mkdtempSync(join(tmpdir(), "deskpet-chrome-"));
const chrome = spawn("google-chrome", ["--headless=new", "--remote-debugging-port=0", `--user-data-dir=${profile}`, "--no-first-run", "--window-size=760,1300", "about:blank"], { stdio: ["ignore", "ignore", "pipe"] });
const endpoint = await new Promise((done) => {
  let text = "";
  chrome.stderr.on("data", (d) => (text += d).match(/ws:\S+/) && done(text.match(/ws:\S+/)[0]));
});
const list = await (await fetch(`http://${new URL(endpoint).host}/json`)).json();
const socket = new WebSocket(list.find((t) => t.type === "page").webSocketDebuggerUrl);
await new Promise((done) => (socket.onopen = done));
const waiting = new Map(), complaints = [];
let lastId = 0, onPacket = () => {};
socket.onmessage = ({ data }) => {
  const m = JSON.parse(data);
  if (m.id) return waiting.get(m.id)(m), waiting.delete(m.id);
  if (m.method === "Runtime.bindingCalled") onPacket(m.params.payload);
  if (m.method === "Runtime.exceptionThrown") complaints.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
  if (m.method === "Log.entryAdded" && m.params.entry.level === "error") complaints.push(`${m.params.entry.text} ${m.params.entry.url ?? ""}`);
};
const call = (method, params = {}) => new Promise((done, fail) => {
  waiting.set(++lastId, (m) => (m.error ? fail(new Error(m.error.message)) : done(m.result)));
  socket.send(JSON.stringify({ id: lastId, method, params }));
});
const run = async (code) => {
  const { result, exceptionDetails } = await call("Runtime.evaluate", { expression: code, awaitPromise: true, returnByValue: true, userGesture: true });
  if (exceptionDetails) throw new Error(exceptionDetails.exception?.description ?? exceptionDetails.text);
  return result.value;
};
const until = async (code, seconds = 6) => {
  for (let i = 0; i < seconds * 20; i++, await wait(50)) if (await run(code).catch(() => false)) return true;
  return false;
};
const shoot = async (name) => writeFileSync(join(SHOTS, `${name}.png`), Buffer.from((await call("Page.captureScreenshot")).data, "base64"));
for (const domain of ["Page", "Runtime", "Log"]) await call(`${domain}.enable`);
await call("Runtime.addBinding", { name: "toPet" });

// The pretend radio and cable, inside the page.
const RADIO = `(() => {
  const bytes = (text) => new TextEncoder().encode(text);
  const world = (window.world = { refuse: false, reach: true, connects: 0, longest: 0 });
  const chr = new EventTarget();
  chr.startNotifications = async () => chr;
  chr.writeValueWithResponse = async (b) => {
    if (world.refuse) throw new DOMException("GATT Error: Not paired.", "NetworkError");
    if (!device.gatt.connected) throw new DOMException("GATT Server is disconnected.", "NetworkError");
    world.longest = Math.max(world.longest, b.length);
    toPet(new TextDecoder().decode(b));
  };
  const device = new EventTarget();
  device.gatt = {
    connected: false,
    async connect() {
      await new Promise((r) => setTimeout(r, 30));
      if (!world.reach) throw new DOMException("Connection attempt failed.", "NetworkError");
      world.connects++;
      this.connected = true;
      return { getPrimaryService: async () => ({ getCharacteristic: async () => chr }) };
    },
    disconnect() { this.connected = false; device.dispatchEvent(new Event("gattserverdisconnected")); },
  };
  world.drop = () => device.gatt.disconnect();
  let feed;
  world.hear = (text) => {   // in packets that split words, as over the air
    const all = bytes(text);
    for (let i = 0; i < all.length; i += 97) {
      const part = all.slice(i, i + 97);
      if (device.gatt.connected) { chr.value = new DataView(part.buffer); chr.dispatchEvent(new Event("characteristicvaluechanged")); }
      try { feed?.enqueue(part); } catch {}
    }
  };
  Object.defineProperty(navigator, "bluetooth", { value: {
    getAvailability: async () => world.off !== true,
    requestDevice: async () => { if (world.cancel) throw new DOMException("User cancelled", "NotFoundError"); return device; } } });
  Object.defineProperty(navigator, "serial", { value: { requestPort: async () => ({
    open: async () => {}, close: async () => {}, setSignals: async () => {},
    readable: new ReadableStream({ start: (c) => (feed = c) }),
    writable: new WritableStream({ write: (b) => toPet(new TextDecoder().decode(b)) }) }) } });
})()`;

let pet, petLog = "";
function wake() {
  pet = spawn(process.argv[2] ?? join(ROOT, "firmware/.pio/build/sim-pet/program"), ["serve", "1 125 9 3 0 0 60 0 2"], { cwd: join(ROOT, "firmware") });
  let text = "";
  pet.stdout.on("data", (d) => {
    const lines = (text += d).split("\n");
    text = lines.pop();
    for (const line of lines) {
      petLog += line + "\n";
      run(`world.hear(${JSON.stringify(line.replace(/^>/, "") + "\n")})`).catch(() => {});
    }
  });
  onPacket = (payload) => pet.stdin.write(payload);
}
const fresh = async () => {
  pet?.kill();
  petLog = "";
  await call("Page.navigate", { url: SITE });
  await until("document.readyState === 'complete' && Boolean(window.world)");
  wake();
};
const text = (id) => run(`document.getElementById("${id}").textContent`);
const click = (id) => run(`document.getElementById("${id}").click()`);
const type = (id, value) => run(`(() => { const e = document.getElementById("${id}"); e.value = ${JSON.stringify(value)}; e.dispatchEvent(new Event("input")); e.dispatchEvent(new Event("change")); })()`);
const on = "!document.getElementById('connected').hidden";

try {
  await call("Page.addScriptToEvaluateOnNewDocument", { source: RADIO });
  await fresh();
  await shoot("1-start");
  await run("world.cancel = true");
  await click("connect");
  await wait(200);
  expect(!(await run(on)) && (await run("document.getElementById('problem').hidden")), "closing the device list is not an error");
  await run("world.cancel = false; world.refuse = true");
  await click("connect");
  expect(await until("document.getElementById('problem').textContent.includes('paired')"), "an unpaired computer is told how to pair");
  await shoot("2-not-paired");
  await run("world.refuse = false");
  await click("connect");
  expect(await until(on), "the page connects");
  expect(await until("document.getElementById('status').textContent === 'Deskpet is content'"), "and shows the pet's mood");
  expect(petLog.includes("clock set by the web page"), "connecting sets the pet's clock");

  await type("text", "Call José’s café");
  await click("important");
  await run("document.querySelector('#add button').click()");
  expect(await until("document.getElementById('reminders').textContent.includes(\"Call Jose's cafe\")"), "a reminder reaches the pet and comes back");
  expect((await text("reminders")).includes("Important"), "marked important");
  await type("text", "Water the plant");
  await type("repeat", "1");
  await type("time", "00:00");
  await run("document.querySelector('#add button').click()");
  expect(await until("document.getElementById('reminders').textContent.includes('Every day')"), "a daily reminder for a time already past starts tomorrow");
  await type("text", "Yesterday");
  await type("day", "2020-01-01");
  await run("document.querySelector('#add button').click()");
  expect(await until("document.getElementById('problem').textContent.includes('already passed')"), "a one-off in the past is refused");
  await type("text", "<img src=x onerror=alert(1)>");
  await run("suggestTime()");
  await run("document.querySelector('#add button').click()");
  expect(await until("document.getElementById('reminders').textContent.includes('<img')") && (await run("document.querySelectorAll('#reminders img').length")) === 0, "code in a reminder is only text");
  await shoot("3-connected");
  expect((await run("world.longest")) <= 180, "messages are split into small packets");

  await type("brightness", "40");
  await click("led");
  await type("quietFrom", "23:15");
  expect(await until("pet.set.brightness === 40 && pet.set.led === false && pet.set.quietFrom === 1395"), "settings reach the pet");

  await type("volume", "70");
  expect(await until("pet.set.volume === 70 && document.getElementById('volumeShown').textContent === '70%'") && petLog.includes("sound: chirp"), "the volume can be set, and the pet chirps to show it");
  await type("volume", "0");
  expect(await until("pet.set.volume === 0 && document.getElementById('volumeShown').textContent === 'Off'"), "and switched off");

  const count = await run("pet.reminders.length");
  await run("document.querySelector('#reminders button').click()");
  expect(await until(`pet.reminders.length === ${count - 1}`), "a reminder can be removed");

  await run(`change({ add: { text: "Tea", at: localSeconds() + 5, repeat: 0, important: false } })`);
  await until("pet.reminders.some((r) => r.text === 'Tea')");
  pet.stdin.write("!skip 90\n");
  expect(await until("document.querySelector('#reminders .now')?.textContent.includes('Tea')"), "the page shows which reminder the pet is holding up");
  await shoot("4-due");
  pet.stdin.write("!tap 180 295\n");
  expect(await until("!pet.reminders.some((r) => r.text === 'Tea') && document.getElementById('status').textContent === 'Deskpet is happy'"), "ticking it off on the pet updates the page");

  for (const task of ["Reply to Sam", "Book the dentist"]) {
    await type("task", task);
    await run("document.querySelector('#addTask button').click()");
  }
  expect(await until("pet.tasks.length === 2 && document.getElementById('tasks').textContent.includes('Book the dentist')"), "tasks reach the pet's wall");
  const jar = await run("pet.treats");
  await run("document.querySelector('#tasks input').click()");
  expect(await until(`pet.tasks[0].done && pet.treats === ${jar + 1} && document.getElementById('treats').textContent.includes('${jar + 1}')`), "ticking one earns a treat");
  await run("document.querySelectorAll('#tasks button')[1].click()");
  expect(await until("pet.tasks.length === 1"), "a task can be removed");
  await click("alarmOn");
  expect(await until("pet.set.alarm === 420 && !document.getElementById('alarm').disabled"), "the sunrise alarm switches on");
  await type("alarm", "06:45");
  expect(await until("pet.set.alarm === 405"), "and can be moved");
  await shoot("7-tasks");
  await click("alarmOn");
  expect(await until("pet.set.alarm === -1"), "and switched off");

  expect((await text("together")).includes("9 days together. All that play has made Deskpet cheeky"), "the page shows how the pet has grown");
  expect((await run("[...document.querySelectorAll('#gifts li')].map((e) => e.textContent).join()")) === "Twirl,Star ball,Scarf", "and what the pet has learned, without giving away the rest");
  expect((await text("next")).includes("Something new within 2 days"), "with no pressure about what comes next");
  expect((await run("[...document.getElementById('wearing').options].map((o) => o.text).join()")) === "Nothing,Scarf", "only unlocked outfits are offered");
  await type("wearing", "1");
  expect(await until("pet.growth.wearing === 1 && document.getElementById('wearing').value === '1'"), "an outfit can be picked");
  await run("change({ wear: 3 })");
  expect(await until("document.getElementById('problem').textContent.includes('unlocked yet')"), "but not one that isn't unlocked");
  await run("problem('')");
  expect((await run("pet.name")) === "" && !(await run("document.getElementById('naming').hidden")) && (await run("document.getElementById('rename').hidden")), "a pet without a name asks for one, and is Deskpet until then");
  await run("scrollTo(0, 0)");
  await shoot("10-naming");
  await run("document.getElementById('firstName').value = '日本'; document.querySelector('#naming button').click()");
  expect(await until("document.getElementById('problem').textContent.includes('different name')"), "a name its screen can't show is turned down kindly");
  await run("document.getElementById('firstName').value = '  Zoë  $& \"<b>'; document.querySelector('#naming button').click()");
  expect(await until("pet.name === 'Zoe $& \"<b>' && document.querySelector('h1').textContent === pet.name && document.getElementById('status').textContent === pet.name + ' is happy'") && (await run("document.querySelectorAll('h1 b').length")) === 0, "odd characters in a name do no harm");
  expect(await run("document.getElementById('naming').hidden && !document.getElementById('rename').hidden && document.title === pet.name"), "a named pet can be renamed instead");
  await run("document.getElementById('newName').value = 'Pip'; document.querySelector('#rename button').click()");
  expect(await until("pet.name === 'Pip' && document.getElementById('together').textContent.includes('made Pip cheeky') && ![...document.querySelectorAll('.name')].some((e) => e.textContent !== 'Pip')"), "and the new name is used everywhere");
  await run("document.getElementById('growth').scrollIntoView()");
  await shoot("11-named");
  await type("forward", "1");
  expect(await until("pet.set.forward === 1"), "how forward the pet is can be set");
  await run("document.getElementById('growth').scrollIntoView()");
  await shoot("8-growth");

  expect(await run("pet.set.signs === true && document.getElementById('signs').checked"), "the signs start switched on");
  await click("signs");
  expect(await until("pet.set.signs === false && !document.getElementById('signs').checked"), "and can be switched off");
  await type("focusFor", "45");
  await run("document.querySelector('#startFocus button').click()");
  expect(await until("pet.focus > 2600 && document.getElementById('status').textContent === 'Pip is concentrating' && document.getElementById('focusing').textContent.includes('until')"), "a focus session can be started");
  expect(await run("document.getElementById('startFocus').hidden && !document.getElementById('endFocus').hidden"), "and only one at a time");
  await run("document.getElementById('focus').scrollIntoView()");
  await shoot("9-focus");
  await click("endFocus");
  expect(await until("pet.focus === 0 && !document.getElementById('startFocus').hidden"), "and ended early");

  const before = await run("world.connects");
  await run("world.reach = false; world.drop()");
  expect(await until("document.getElementById('status').textContent.startsWith('Lost Pip')"), "a lost connection is noticed");
  await wait(3500);
  await run("world.reach = true");
  expect(await until(on, 9), "and comes back by itself");
  expect((await run("world.connects")) === before + 1, "with a single connection");
  for (let i = 0; i < 25; i++) await run(`change({ add: { text: "Number ${i} with some words to make it long enough", at: localSeconds() + 9000 + ${i}, repeat: 0 } })`);
  expect(await until("document.getElementById('problem').textContent.includes('20 reminders') && pet.reminders.length === 20"), "a full list says so");
  await run("window.kept = pet; pet = { ...pet, tasks: undefined, treats: undefined, growth: undefined, set: { ...pet.set, alarm: undefined, forward: undefined, volume: undefined, signs: undefined }, focus: undefined, name: undefined }; show()");
  expect((await run("document.getElementById('today').hidden && document.getElementById('growth').hidden && document.getElementById('forwardLabel').hidden && document.getElementById('volumeLabel').hidden")) && !(await run("document.getElementById('alarmOn').checked")), "an older the pet still works with the page");
  await run("pet = kept; show()");
  await click("disconnect");
  await wait(1500);
  expect(!(await run(on)) && (await text("status")) === "Not connected", "disconnect stays disconnected");

  await fresh();
  pet.stdin.write('{"add":{"te');
  await wait(200);
  await click("connect");
  expect(await until(on), "a message cut off by closing an earlier page doesn't stop the next one");
  expect(await run("document.getElementById('problem').hidden"), "or show up as a problem");

  await fresh();
  await click("cable");
  expect(await until(on), "the page works over the cable too");
  expect((await text("status")) === "Deskpet is content", "and ignores the pet's log lines");

  await call("Emulation.setDeviceMetricsOverride", { width: 390, height: 1200, deviceScaleFactor: 1, mobile: true });
  await call("Emulation.setEmulatedMedia", { features: [{ name: "prefers-color-scheme", value: "dark" }] });
  await wait(200);
  expect(await run("document.documentElement.scrollWidth <= innerWidth"), "nothing spills off a phone screen");
  await shoot("5-phone-dark");
  await call("Emulation.clearDeviceMetricsOverride");
  await call("Emulation.setEmulatedMedia", { features: [] });

  await call("Page.navigate", { url: `${SITE}install.html` });
  expect(await until("customElements.get('esp-web-install-button') && document.querySelector('esp-web-install-button').shadowRoot"), "the installer loads");
  const manifest = await run("fetch('firmware/manifest.json').then((r) => r.json())");
  const sizes = await run(`Promise.all(${JSON.stringify(manifest.builds[0].parts.map((p) => p.path))}.map((p) => fetch('firmware/' + p).then((r) => r.ok && r.arrayBuffer()).then((b) => b.byteLength)))`);
  expect(sizes.length === 4 && sizes.every((s) => s > 1000) && sizes[3] > 700000, "and finds all four parts of the firmware");
  await wait(300);
  await shoot("6-install");
  expect(complaints.length === 0, "Chrome reports no errors");
  complaints.forEach((c) => console.log("   ", c));
} finally {
  pet?.kill();
  const closed = new Promise((done) => chrome.once("exit", done));
  call("Browser.close").catch(() => {});   // lets its helpers finish too
  await Promise.race([closed, wait(5000).then(() => chrome.kill())]);
  server.close();
  socket.close();
  rmSync(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 200 });
}
console.log(failed ? "SOME CHECKS FAILED" : "all checks passed");
process.exit(failed ? 1 : 0);
