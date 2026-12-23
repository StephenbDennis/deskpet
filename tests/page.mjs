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
  if (m.method === "Fetch.requestPaused") answerSearch(m.params);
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
const logs = async (text, seconds = 6) => {   // whether the pet says this in its log, soon
  for (let i = 0; i < seconds * 20 && !petLog.includes(text); i++) await wait(50);
  return petLog.includes(text);
};
const shoot = async (name) => writeFileSync(join(SHOTS, `${name}.png`), Buffer.from((await call("Page.captureScreenshot")).data, "base64"));
for (const domain of ["Page", "Runtime", "Log"]) await call(`${domain}.enable`);
const ahead = 14 - new Date().getUTCHours();   // somewhere it is just past two in the afternoon, so the pet is awake whenever this runs
await call("Emulation.setTimezoneOverride", { timezoneId: ahead ? `Etc/GMT${ahead > 0 ? "-" : "+"}${Math.abs(ahead)}` : "Etc/GMT" });
await call("Runtime.addBinding", { name: "toPet" });

// The town search never leaves this computer: the browser asks here instead.
const TOWNS = [
  { name: "London", admin1: "England", country: "United Kingdom", latitude: 51.50853, longitude: -0.12574 },
  { name: "London", admin1: "Ontario", country: "Canada", latitude: 42.98339, longitude: -81.23304 },
  { name: "London", admin1: "Kentucky", country: "United States", country_code: "US", latitude: 37.12898, longitude: -84.08326 },
  { name: "Zürich", admin1: "Zurich", country: "Switzerland", latitude: 47.36667, longitude: 8.55 },
];
const searches = [];
const answerSearch = ({ requestId, request }) => {
  searches.push(request);
  const wanted = new URL(request.url).searchParams.get("name").toLowerCase();
  if (wanted === "offline") return call("Fetch.failRequest", { requestId, errorReason: "BlockedByClient" });
  const results = TOWNS.filter((t) => t.name.toLowerCase() === wanted);
  call("Fetch.fulfillRequest", { requestId, responseCode: 200, responseHeaders: [{ name: "Access-Control-Allow-Origin", value: "*" }, { name: "Content-Type", value: "application/json" }], body: Buffer.from(JSON.stringify(results.length ? { results } : {})).toString("base64") });
};
await call("Fetch.enable", { patterns: [{ urlPattern: "https://*" }] });

// The pretend radio and cable, inside the page.
const RADIO = `(() => {
  const bytes = (text) => new TextEncoder().encode(text);
  const world = (window.world = { refuse: false, reach: true, connects: 0, longest: 0, packets: 0 });
  const chr = new EventTarget();
  chr.startNotifications = async () => chr;
  chr.writeValueWithResponse = async (b) => {
    if (world.refuse) throw new DOMException("GATT Error: Not paired.", "NetworkError");
    if (!device.gatt.connected) throw new DOMException("GATT Server is disconnected.", "NetworkError");
    world.packets++;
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
      if (line.startsWith("!mouse ")) {   // the pet moves the cursor, which only the small window shows here
        run(`window.nudge?.(${line.split(" ").slice(1).join()})`).catch(() => {});
        continue;
      }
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
const WATCH = `window.crowd = 0, window.look = () => {   // the most places the pet was in at once
  const seen = [...document.querySelectorAll('#portrait:not(.gone), #chaser, #peeker')].filter((e) => e.checkVisibility()).length + (nest && !$('visitor').hidden ? 1 : 0);
  crowd = Math.max(crowd, seen);
  requestAnimationFrame(look);
}, look()`;
const text = (id) => run(`document.getElementById("${id}").textContent`);
const click = (id) => run(`document.getElementById("${id}").click()`);
const type = (id, value) => run(`(() => { const e = document.getElementById("${id}"); e.value = ${JSON.stringify(value)}; e.dispatchEvent(new Event("input")); e.dispatchEvent(new Event("change")); })()`);
const on = "!document.getElementById('connected').hidden && !document.getElementById('connected').classList.contains('waiting')";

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
  expect((await run("[...document.getElementById('wearing').options].map((o) => o.text).join()")) === "Nothing,Scarf,Whatever suits the season", "only unlocked outfits are offered");
  await type("wearing", "1");
  expect(await until("pet.growth.wearing === 1 && document.getElementById('wearing').value === '1'"), "an outfit can be picked");
  await run("change({ wear: 3 })");
  expect(await until("document.getElementById('problem').textContent.includes('unlocked yet')"), "but not one that isn't unlocked");
  await run("problem('')");
  expect((await run("pet.name")) === "" && !(await run("document.getElementById('naming').hidden")) && (await run("document.getElementById('rename').hidden")), "a pet without a name asks for one, and is Deskpet until then");
  const looks = (kind, where) => `(() => { const all = [...document.querySelectorAll("${where} .animals button")]; return pet.animal === "${kind}" && all.length === 4 && all.every((b) => !b.hidden && b.firstElementChild.naturalWidth === 40 && (b.value === "${kind}") === (b.getAttribute("aria-pressed") === "true")) && ${shownAs(kind)}; })()`;
  const shownAs = (kind) => `(["portrait", "chaser"].every((id) => document.getElementById(id).src.includes("/pictures/${kind}/") && document.getElementById(id).naturalWidth === 40) && document.querySelector("#peeker img").src.includes("/${kind}/") && document.getElementById("portrait").alt.includes("${kind}"))`;
  expect(await run("document.getElementById('intro').hidden && document.querySelector('#naming .animals').hidden && !document.getElementById('pets').hidden && !document.getElementById('pets').open"), "no parcel comes for a pet that is there already, and the list of pets is folded away");
  await run("scrollTo(0, 0)");
  await shoot("10-naming");
  await run("document.getElementById('firstName').value = '日本'; document.querySelector('#firstNaming button').click()");
  expect(await until("document.getElementById('problem').textContent.includes('different name')"), "a name its screen can't show is turned down kindly");
  await run("document.getElementById('firstName').value = '  Zoë  $& \"<b>'; document.querySelector('#firstNaming button').click()");
  expect(await until("pet.name === 'Zoe $& \"<b>' && document.querySelector('h1').textContent === pet.name && document.getElementById('status').textContent === pet.name + ' is happy'") && (await run("document.querySelectorAll('h1 b').length")) === 0, "odd characters in a name do no harm");
  expect(await run("document.getElementById('naming').hidden && !document.getElementById('rename').hidden && document.title === pet.name"), "a named pet can be renamed instead");
  await run("document.getElementById('newName').value = 'Pip'; document.querySelector('#rename button').click()");
  expect(await until("pet.name === 'Pip' && document.getElementById('together').textContent.includes('made Pip cheeky') && ![...document.querySelectorAll('.name')].some((e) => e.textContent !== 'Pip')"), "and the new name is used everywhere");
  const petRow = (i, label) => `[...document.querySelectorAll('#petList li')][${i}].querySelectorAll('button')[[...[...document.querySelectorAll('#petList li')][${i}].querySelectorAll('button')].findIndex((b) => b.textContent === '${label}')]`;
  const petRows = () => run("[...document.querySelectorAll('#petList li')].map((li) => li.innerText.replace(/\\s+/g, ' ').trim()).join('|')");
  const moveIn = async (kind, name) => {
    await click("openParcel");
    await run(`document.querySelector('#kinds button[value=${kind}]').click()`);
    await run(`document.getElementById('petName').value = '${name}'; document.querySelector('#introName .primary').click()`);
    const came = await until(`pet.name === '${name}' && pet.animal === '${kind}' && !document.querySelector('[data-step=hello]').hidden && document.getElementById('helloName').textContent === 'Hello! I’m ${name}.'`);
    await wait(300);
    pet.stdin.write("!tap 120 294\n");   // and on its own screen
    return came;
  };
  await run("document.getElementById('pets').open = true");
  expect((await petRows()) === "Pip 9 days together, out now Remove", "the list shows who lives here");
  await click("newPet");
  expect(await run("!document.getElementById('intro').hidden && !document.querySelector('[data-step=parcel]').hidden && !document.getElementById('keepShut').hidden && document.getElementById('parcel').naturalWidth === 36 && document.getElementById('newPet').disabled"), "a new pet comes in a parcel");
  await shoot("23-parcel");
  await click("openParcel");
  await shoot("24-who");
  await run("document.querySelector('#kinds button[value=fox]').click()");
  await click("idea");
  expect((await run("document.getElementById('petName').value")) === "Rusty" && (await run("document.getElementById('insider').src.endsWith('/fox/content.png')")), "it can suggest a name");
  await wait(150);
  await shoot("25-name");
  await click("backToKinds");
  await click("backToParcel");
  expect((await moveIn("fairy", "Fern")) && (await until(shownAs("fairy"))) && (await logs("hello from Fern")), "somebody says who it is and what it is called, and out it comes, here and on its own screen");
  expect((await run("document.getElementById('tips').children.length")) === 0 && (await run("pet.growth.days")) === 0, "with days of its own, and no explaining the second time");
  await run("scrollTo(0, 0)");
  await shoot("11-fairy");
  await click("metIt");
  expect((await petRows()) === "Pip 9 days together Call Remove|Fern New here, out now Remove", "now there are two");
  await wait(500);
  await run(petRow(0, "Call") + ".click()");
  expect((await until("pet.name === 'Pip' && pet.growth.days === 9 && pet.growth.wearing === 1")) && (await until(shownAs("owl"))), "the first can be called back, as it was");
  await click("newPet");
  expect((await moveIn("dragon", "Basil")) && (await until("document.getElementById('newPet').disabled && document.getElementById('petsNote').textContent.includes('full house')")), "three is a full house");
  await click("metIt");
  await run("document.getElementById('pets').scrollIntoView({ block: 'center' })");
  await run(petRow(1, "Remove") + ".click()");
  await shoot("26-pets");
  await run(petRow(1, "Keep") + ".click()");
  expect((await run("pet.pets.length")) === 3 && (await petRows()).includes("Fern New here Call Remove"), "removing one asks first");
  await run(petRow(1, "Remove") + ".click()");
  await run(petRow(1, "Remove for good") + ".click()");
  expect((await until("pet.pets.length === 2 && !document.getElementById('newPet').disabled")) && (await petRows()) === "Pip 9 days together Call Remove|Basil New here, out now Remove", "and then it is gone, which makes room for another");
  await wait(500);
  await run(petRow(0, "Call") + ".click()");
  await until("pet.name === 'Pip'");
  await run(petRow(1, "Remove") + ".click()");
  await run(petRow(1, "Remove for good") + ".click()");
  await until("pet.pets.length === 1");
  await run("window.kept = pet, pet = { ...pet, animals: undefined, pets: undefined, animal: 'owl' }, show()");
  expect(await run("document.getElementById('pets').hidden && document.getElementById('intro').hidden && [...document.querySelectorAll('.animals:not(#kinds)')].every((group) => !group.hidden && [...group.children].map((b) => b.hidden).join() === 'false,false,false,true')"), "a pet from before there were three can still change what it is, but not into what it doesn't know");
  await run("pet = { ...kept, pets: undefined }, show()");
  expect(await until(looks("owl", "#growth")), "and shows what it is now");
  await run("document.querySelector('#growth button[value=dragon]').click()");
  expect((await until("pet.animal === 'dragon'")) && (await until(shownAs("dragon"))) && (await run("pet.name === 'Pip' && pet.growth.days === 9 && pet.growth.wearing === 1")), "it keeps its name, clothes and days");
  await run("document.getElementById('growth').scrollIntoView()");
  await shoot("11-named");
  await type("activity", "8");
  expect(await until("pet.set.activity === 8 && pet.pace === 35 && document.getElementById('activityShown').textContent === '8 of 10' && document.getElementById('activityHelp').textContent.includes('a trick about every 21 minutes and sometimes asks you to play') && document.getElementById('forwardLabel').hidden"), "how active the pet is can be set, and the page says what that means");
  await run("document.getElementById('activityLabel').scrollIntoView({ block: 'center' })");
  await shoot("28-activity");
  await type("activity", "0");
  expect(await until("pet.pace === 0 && document.getElementById('activityHelp').textContent.includes('Pip stays put')"), "down to nothing at all");
  await type("activity", "5");
  await until("pet.pace === 100");
  await run("document.getElementById('growth').scrollIntoView()");
  await shoot("8-growth");

  expect(await run("pet.set.signs === true && document.getElementById('signs').checked"), "the signs start switched on");
  await click("signs");
  expect(await until("pet.set.signs === false && !document.getElementById('signs').checked"), "and can be switched off");
  expect(await until("pet.set.south === false && document.getElementById('south').value === '0'"), "the page tells the pet which half of the world it is in");
  await type("south", "1");
  expect(await until("pet.set.south === true"), "and that can be changed");
  expect(await run("document.getElementById('birthDay').disabled && document.getElementById('birthMonth').options.length === 13"), "a birthday is up to you");
  await type("birthMonth", "2");
  await type("birthDay", "31");
  expect(await until("pet.set.birthday === 229 && document.getElementById('birthDay').value === '29'"), "a birthday can be set, and is always a real date");
  await run("document.getElementById('yearly').scrollIntoView({ block: 'center' })");
  await shoot("12-birthday");
  await type("birthMonth", "0");
  expect(await until("pet.set.birthday === 0"), "and cleared");
  await type("focusFor", "45");
  await run("document.querySelector('#startFocus button').click()");
  expect(await until("pet.focus > 2600 && document.getElementById('status').textContent === 'Pip is concentrating' && document.getElementById('focusing').textContent.includes('until')"), "a focus session can be started");
  expect(await run("document.getElementById('startFocus').hidden && !document.getElementById('endFocus').hidden"), "and only one at a time");
  await run("document.getElementById('focus').scrollIntoView()");
  await shoot("9-focus");
  await click("endFocus");
  expect(await until("pet.focus === 0 && !document.getElementById('startFocus').hidden"), "and ended early");

  await run("scrollTo(0, 0)");
  await run("window.sent = []; window.realSend = send; send = (m) => (sent.push(m), realSend(m))");
  const cursorTo = (x, y) => call("Input.dispatchMouseEvent", { type: "mouseMoved", x, y });
  const looked = () => run("JSON.stringify(sent.filter((m) => m.look).map((m) => m.look))");
  for (const [x, y] of [[40, 40], [376, 640], [720, 1200]]) await cursorTo(x, y), await wait(350);
  expect((await looked()) === "[[-1,-1],[0,0],[1,1]]", "the pet hears which way the cursor went on the page");
  await run("sent.length = 0");
  for (let i = 0; i < 25; i++) await cursorTo(20 + i * 28, 40), await wait(10);
  await wait(400);
  const swept = JSON.parse(await looked());
  expect(swept.length >= 2 && swept.length <= 4 && String(swept.at(-1)) === "1,-1", "a few times at most, and it ends up looking the right way");
  await run("sent.length = 0; window.kept = pet; pet = { ...pet, mood: 'asleep' }");
  await cursorTo(40, 640);
  await run("pet = { ...kept, looks: undefined }");
  await cursorTo(700, 640);
  await wait(350);
  expect((await looked()) === "[]", "but not while it sleeps, or if it is too old to look");
  await run("pet = kept; send = realSend; delete window.sent");
  expect(await run("document.getElementById('peeker').hidden && !document.getElementById('play').hidden"), "nobody peeks out before hide and seek");
  pet.stdin.write("time 14:20\nroom 3\n");
  let hid = false;
  for (let i = 0; i < 25 && !hid; i++) {   // it picks the page about one time in three
    pet.stdin.write("!skip 3\n!tap 210 296\n");
    if (!(await until("pet.hiding > 0"))) continue;
    hid = (await run("pet.hiding === 2")) && (await logs("hides on the web page")) && (await until("pet.hiding === 2 && !document.getElementById('peeker').hidden"));
    if (hid) break;
    pet.stdin.write("!tap 210 296\n");    // the toy box again, which ends the game
    await until("pet.hiding === 0");
  }
  expect(hid, "in hide and seek, it sometimes hides on the page");
  expect((await text("status")).startsWith("Pip is hiding") && (await run("getComputedStyle(document.getElementById('portrait')).visibility")) === "hidden", "and the page says to look for it");
  await run("document.getElementById('peeker').scrollIntoView({ block: 'center' })");
  await shoot("13-peeking");
  const seen = `(() => { const r = document.getElementById('peeker').getBoundingClientRect(); return document.elementFromPoint(r.left + 14, r.top + 12)?.closest('#peeker') !== null && document.elementFromPoint(r.left + 40, r.top + 60)?.closest('#peeker') === null; })()`;
  await run("document.getElementById('peeker').style.animation = 'none'");
  expect(await run(seen), "only its ears can be seen, and they can be clicked");
  const ears = await run("(() => { const r = document.getElementById('peeker').getBoundingClientRect(); return { x: r.left + 14, y: r.top + 12 }; })()");
  for (const type of ["mousePressed", "mouseReleased"]) await call("Input.dispatchMouseEvent", { type, ...ears, button: "left", clickCount: 1 });
  expect(await until("pet.hiding === 0 && document.getElementById('peeker').hidden") && petLog.includes("found after"), "a click finds it");

  const hunt = (still) => run(`(() => {   // plays a whole game without waiting for it
    const h = new Hunter(560, 260), at = (a) => ({ x: 280 + 250 * Math.cos(a), y: 130 + 110 * Math.sin(a) });
    const gap = (a) => Math.hypot(at(a).x - h.x, at(a).y - h.y);
    let angle = 0, way = 1, spot = at(0), decided = 0;
    for (let i = 0; i < 60 * 300; i++) {
      if (!${still} && i > decided) decided = i + 15, way = gap(angle + 0.4) > gap(angle - 0.4) ? 1 : -1;   // four times a second, as a person might
      if (!${still} && gap(angle) < 220) angle += way * 0.03;
      spot = at(angle);
      if (h.step(1 / 60, spot)) return h.time;
      if (h.x < 40 || h.x > 520 || h.y < 40 || h.y > 220) return -1;
    }
    return 300;
  })()`);
  const times = { still: [], moving: [] };
  for (let i = 0; i < 20; i++) times.still.push(await hunt(true)), times.moving.push(await hunt(false));
  const middle = (list) => list.sort((a, b) => a - b)[10];
  console.log(`  cursor tag lasts ${middle(times.still).toFixed(1)} s standing still, and ${middle(times.moving).toFixed(1)} s running in circles`);
  expect(times.still.every((t) => t > 1 && t < 12) && times.moving.every((t) => t > 0 && t < 300) && middle(times.moving) > middle(times.still) * 1.5, "cursor tag always ends, and lasts longer if you run");
  await run("document.getElementById('play').scrollIntoView()");
  const field = await run("(() => { const r = document.getElementById('field').getBoundingClientRect(); return { x: r.x, y: r.y, width: r.width, height: r.height }; })()");
  const move = (x, y) => call("Input.dispatchMouseEvent", { type: "mouseMoved", x: field.x + x, y: field.y + y });
  await until("!document.getElementById('startTag').disabled");
  await run(WATCH);
  expect(await run("document.getElementById('chaser').hidden && !document.getElementById('portrait').classList.contains('gone')"), "before a game nobody is in the field, as the pet is on its own screen");
  for (const type of ["mousePressed", "mouseReleased"]) await call("Input.dispatchMouseEvent", { type, x: field.x + field.width / 2, y: field.y + field.height / 2, button: "left", clickCount: 1 });
  expect(await until("tag !== null && document.getElementById('startTag').hidden"), "cursor tag starts");
  expect((await until("tag?.here && pet.tagging && !document.getElementById('chaser').hidden")) && petLog.includes("hops into the field"), "the pet leaves its own screen for the field");
  await move(field.width - 40, 60);
  await wait(900);
  await shoot("14-cursor-tag");
  await move(-30, -30);
  expect(await until("document.getElementById('tagResult').textContent.includes('Come back')"), "it waits when the cursor leaves");
  await move(field.width - 60, 200);
  expect(await until("tag === null && document.getElementById('tagResult').textContent.startsWith('Caught after')", 15) && (await logs("cursor tag, ")), "and catches a cursor that stands still");
  expect((await until("pet.tagging === false && document.getElementById('chaser').hidden && !document.getElementById('startTag').hidden")) && petLog.split("hops into the field").at(-1).includes("back in its room"), "then it goes home");
  await run("startTag({ clientX: 0, clientY: 0 })");
  await until("tag?.here");
  pet.stdin.write("!tap 120 260\n");      // the sign on its own screen
  expect(await until("tag === null && pet.tagging === false && document.getElementById('chaser').hidden && document.getElementById('tagResult').textContent.startsWith('Pip had to go home.')"), "called home in the middle of a game, it goes");
  expect((await run("crowd")) === 1, "and it was only ever in one place");
  await run("pet.tag = 0, send({ hello: 1 })");   // so that what comes next is from the pet
  expect(await until("pet.tag > 0 && document.getElementById('tagResult').textContent.includes('Your best is')"), "the pet remembers the best time");
  await shoot("15-caught");

  expect((await run("pet.letters")) === 0 && (await run("document.getElementById('received').hidden")), "no doodles at first");
  await click("sendDoodle");
  expect((await text("problem")).includes("nothing on the paper"), "an empty paper isn't sent");
  await run("document.getElementById('pad').scrollIntoView({ block: 'center' })");
  const paper = await run("(() => { const r = document.getElementById('pad').getBoundingClientRect(); return { x: r.x, y: r.y, size: r.width }; })()");
  const pen = (type, x, y) => call("Input.dispatchMouseEvent", { type, x: paper.x + (x + 0.5) * paper.size / 40, y: paper.y + (y + 0.5) * paper.size / 40, button: "left", buttons: type === "mouseReleased" ? 0 : 1, clickCount: 1 });
  const draw = async (colourIndex, points) => {
    await run(`document.querySelectorAll('.swatch')[${colourIndex}].click()`);
    await pen("mousePressed", ...points[0]);
    for (const p of points.slice(1)) await pen("mouseMoved", ...p);
    await pen("mouseReleased", ...points[points.length - 1]);
  };
  await draw(1, [[20, 34], [6, 18], [8, 10], [14, 8], [20, 14], [26, 8], [32, 10], [34, 18], [20, 34]]);   // a heart
  await draw(5, [[4, 38], [36, 38]]);
  expect((await run("drawing.filter((c) => c === 6).length")) === 33 && (await run("drawing[34 * 40 + 20]")) === 2, "a drag leaves a line without gaps, in the colour chosen");
  await draw(7, [[20, 38]]);
  expect((await run("drawing.filter((c) => c === 6).length")) === 30, "and the rubber rubs out");
  const sent = await run("packed(drawing)");
  await shoot("16-doodle");
  await click("sendDoodle");
  expect(await until("pet.letters === 1 && drawing.every((c) => !c) && document.getElementById('lettersWaiting').textContent.includes('is holding a doodle')"), "a doodle can be sent");
  expect(await until("pet.mood === 'excited'"), "and the pet is thrilled");
  await run("world.longest = 0");
  pet.stdin.write("!skip 60\nroom 1\n!skip 5\n!tap 116 200\n!skip 1\n!shot h9-from-the-page\n");
  expect(await until("pet.letters === 0") && petLog.includes("a doodle comes out, 0 left"), "opening it on the pet shows on the page");
  pet.stdin.write("!tap 180 294\n!skip 2\nroom 2\n!skip 3\n!tap 100 224\n!skip 1\n!drag 30 30 200 200\n!tap 200 298\n!skip 3\n");
  expect(await until("!document.getElementById('received').hidden", 8), "and a doodle drawn on the pet arrives on the page");
  expect((await run("(() => { const d = document.getElementById('fromPet').getContext('2d').getImageData(0, 0, 40, 40).data; const at = (x, y) => d[(y * 40 + x) * 4]; return at(5, 5) === 0x3a && at(20, 20) === 0x3a && at(5, 30) === 0xfd; })()")), "just as it was drawn");
  await run("document.getElementById('received').scrollIntoView({ block: 'end' })");
  await shoot("17-received");
  expect(sent.length === 800 && (await run(`JSON.stringify([...unpacked(packed(unpacked(${JSON.stringify(sent)})))]) === JSON.stringify([...unpacked(${JSON.stringify(sent)})])`)), "packing loses nothing");

  // Weather
  await run("window.shownWeather = () => document.getElementById('weatherNow').textContent, null");
  expect((await run("shownWeather()")).includes("Give Pip your Wi-Fi and a town") && (await run("document.getElementById('weatherButtons').hidden")) && !searches.length, "the weather waits for a network and a town");
  const save = () => run("document.querySelector('#weatherForm button').click()");
  await run("document.getElementById('network').value = 'Home & Garden'; document.getElementById('password').value = 'correct horse'; document.getElementById('town').value = 'London'");
  await run("window.note = () => document.getElementById('townNote').textContent; window.before = world.packets");
  await save();
  expect(await until("!document.getElementById('towns').hidden && document.getElementById('towns').options.length === 3 && note().includes('Pick yours')"), "a town that exists more than once has to be picked");
  expect(await run("world.packets === before && !document.getElementById('connected').hidden && document.getElementById('problem').hidden"), "the page finds it by itself, without a word to the pet");
  await run("document.getElementById('weather').scrollIntoView()");
  await shoot("18-weather-form");
  const seconds = await run("localSeconds()"), hour = Math.floor(seconds / 3600) * 3600, midnight = Math.floor(seconds / 86400) * 86400;
  const forecast = { utc_offset_seconds: 0, hourly: { time: Array.from({ length: 12 }, (_, i) => hour + i * 3600), temperature_2m: Array(12).fill(-3.6), weather_code: Array(12).fill(73) }, daily: { time: [midnight, midnight + 86400], weather_code: [73, 3], temperature_2m_max: [0, 4], temperature_2m_min: [-6, 1], precipitation_probability_max: [70, 5] } };
  pet.stdin.write(`!wifi 4\n`);
  await run("document.getElementById('towns').value = '1'; document.getElementById('towns').onchange()");
  await save();
  expect(await until("pet.weather.network === 'Home & Garden' && pet.weather.place === 'London, Ontario, Canada' && document.getElementById('password').value === ''"), "then it all reaches the pet, and the password leaves the page");
  expect(await until("shownWeather().includes('password was refused')", 12), "a wrong password is explained");
  expect(petLog.includes("latitude=43.0&longitude=-81.2") && !petLog.includes("correct horse") && !(await run("JSON.stringify(pet)")).includes("horse"), "the pet asks for roughly the right place, and never repeats the password");
  pet.stdin.write(`{"time":${seconds}}\n!wifi 2 ${JSON.stringify(forecast)}\n`);
  await run("document.getElementById('degrees').value = '0'; document.getElementById('degrees').onchange(); document.getElementById('password').value = 'correct horse'; pet = { ...pet, weather: { ...pet.weather, fahrenheit: true } }; show()");   // an older report arrives just then
  await save();
  expect(await until("shownWeather().startsWith('Snow, -4°C in London, Ontario, Canada. Checked at ')", 12), "and the right one brings the weather");
  await shoot("19-weather");
  await run("document.getElementById('degrees').value = '1'; document.getElementById('degrees').onchange()");
  expect(await until("shownWeather().startsWith('Snow, 26°F')"), "in Fahrenheit too");
  await run("document.getElementById('town').value = 'zürich'; document.getElementById('town').oninput()");
  await save();
  expect(await until("pet.weather.place === 'Zurich, Switzerland'"), "a town that exists once needs no picking");
  await run("document.getElementById('town').value = 'Nowhere at all'; document.getElementById('town').oninput()");
  await click("findTown");
  expect(await until("note().includes('No town by that name')"), "one that doesn't exist says so");
  expect(await run("(() => { const a = document.getElementById('townNote').getBoundingClientRect(), b = document.getElementById('findTown').getBoundingClientRect(); return a.top - b.bottom < 40; })()"), "right beside the button");
  await run("document.getElementById('town').value = 'offline'; document.getElementById('town').oninput()");
  await click("findTown");
  expect(await until("note().includes('town search didn’t answer')"), "and so does a search that is blocked");
  complaints.splice(0, complaints.length, ...complaints.filter((c) => !c.includes("ERR_BLOCKED_BY_CLIENT")));
  // The pet is out of reach meanwhile
  await run("world.reach = false, world.drop()");
  expect(await until("document.getElementById('status').textContent.startsWith('Lost Pip')") && (await run("!document.getElementById('weatherForm').closest('[hidden]') && document.getElementById('weather').checkVisibility() && !document.getElementById('hop').checkVisibility()")), "without the pet, the weather form stays");
  await run("document.getElementById('town').value = 'London, Kentucky'; document.getElementById('town').oninput()");
  await click("findTown");
  expect(await until("document.getElementById('town').value === 'London, Kentucky, United States' && note().startsWith('Found London, Kentucky')"), "a town can be found all the same, and a state or country narrows it down");
  await shoot("19-weather-alone");
  await run("document.getElementById('password').value = 'another horse'");
  await save();
  expect(await until("note().startsWith('Ready. Pip gets this') && document.getElementById('password').value === 'another horse'"), "what is saved now waits");
  const heardSo = petLog.length;
  await run("world.reach = true");
  expect((await until("pet?.weather.place === 'London, Kentucky, United States' && note() === 'Pip has it.' && document.getElementById('password').value === ''", 12)) && !petLog.slice(heardSo).includes("another horse"), "and reaches the pet once it is back");
  await run("document.getElementById('password').value = 'a third horse', parcel = null, document.querySelector('#weatherForm button').click(), weatherRefused()");
  expect(await run("parcel === null && note() === '' && document.getElementById('password').value !== ''"), "if the pet turns it down, it isn't sent again and again");
  await run("document.getElementById('password').value = ''");
  expect(searches.length === 5 && searches.every((s) => s.url.startsWith("https://geocoding-api.open-meteo.com/v1/search?name=") && !s.headers.Referer && !s.headers.Cookie && !s.url.includes("horse")), "only the town's name is sent out");
  expect((await run("fetch('https://example.com/').then(() => 'sent', () => 'blocked')")) === "blocked" && searches.length === 5, "and the page can't reach anywhere else");
  complaints.splice(0, complaints.length, ...complaints.filter((c) => !c.includes("https://example.com")));
  await run("document.getElementById('forgetWeather').click(), show()");   // an older report arrives just then
  expect(await until("pet.weather.network === '' && pet.weather.place === '' && document.getElementById('network').value === ''"), "all of it can be forgotten");
  await run("problem('')");

  // On the computer
  expect(!(await run("document.getElementById('hop').hidden")) && (await run("document.getElementById('nest').hidden")), "the pet can be asked over");
  await run("document.getElementById('hop').scrollIntoView({ block: 'center' })");
  await run("startHop()");
  expect(await until("nest && pet.hop === 1 && !$('visitor').hidden && $('visitor').firstElementChild.naturalWidth === 40") && petLog.includes("hops to the computer"), "it hops to a small window of its own");
  expect(await run("nest.window !== window && $('visitor').ownerDocument === nest.window.document && document.getElementById('visitor') === null && !document.getElementById('endHop').hidden"), "which floats apart from the page");
  // The browser can't photograph that window, so its insides are shown on the page for a moment.
  const portrait = async (name) => {
    await run("window.copy = $('nest').cloneNode(true), copy.style.cssText = 'position:fixed;inset:auto;left:20px;top:20px;width:260px;height:280px;z-index:9;border:2px solid #3a261c', document.body.append(copy), copy.querySelector('canvas').getContext('2d').drawImage($('sketches'), 0, 0)");
    await wait(200);
    await shoot(name);
    await run("copy.remove()");
  };
  expect(await until("nest.act?.name === 'wave' && $('visitor').firstElementChild.src.endsWith('/wave.png')"), "it waves hello");
  // Every act from start to end, at the window's real size, on a clock that is turned by hand
  await run("$('nest').style.cssText = 'inset:auto;left:0;top:0;width:260px;height:280px', Object.defineProperties(nest.window, { innerWidth: { value: 260, configurable: true }, innerHeight: { value: 280, configurable: true } }), null");
  await run("finish(), nest.lively = nest.next = 1e9, nest.window.clearTimeout(nest.life), nest.window.clearInterval(nest.game)");
  const everything = (keep) => run(`(() => {
    const clock = nest.window.performance, real = clock.now.bind(clock), report = {}, wide = nest.window.innerWidth;
    let now = real();
    Object.defineProperty(clock, "now", { value: () => now, configurable: true });
    if (${keep}) window.copies = [];
    const when = { wave: 0.3, twirl: 0.2, somersault: 0.5, juggle: 1, dance: 1, ball: 1.6, plane: 0.95, sit: 3, peek: 3.6, vanish: 0.4, tea: 1, dream: 1, doze: 2, sulk: 0.5, land: 1.5 };
    const play = (name, how, x) => {
      put(x, name === "land" ? 90 : 0);
      perform(name, how);
      nest.window.clearInterval(nest.film);
      const began = now, seen = new Set(), away = [];
      let shot = false;
      while (nest.act && now - began < 30000) {
        now += 33;
        film();
        seen.add($("visitor").firstElementChild.src.split("/").at(-1).split(".")[0]);
        if (${keep} && !shot && x === 70 && now - began > when[name] * 1000) shot = true, copies.push($("nest").cloneNode(true)), delete copies.at(-1).querySelector("#visitor img").dataset.pose;
      }
      return { lasted: (now - began) / 1000, ended: !nest.act, x: nest.x, y: nest.y, left: $("things").children.length, shown: $("visitor").style.visibility === "", frames: [...seen] };
    };
    for (const name of Object.keys(ACTS)) report[name] = [0, 70, wide - 120].map((x) => play(name, name === "land" ? true : undefined, x));
    report.thrown = [10, 130, 250].map((x) => play("ball", { x, y: 20, along: 60, down: 0, kicks: 0, thrown: true }, 0));
    delete clock.now;
    return { report, wide, ready: nest.ready.map((i) => [i.src, i.complete && i.naturalWidth > 0]) };
  })()`);
  const resize = (wide, high) => run(`Object.defineProperties(nest.window, { innerWidth: { value: ${wide}, configurable: true }, innerHeight: { value: ${high}, configurable: true } }), null`);
  const flat = ({ report, wide }) => Object.entries(report).flatMap(([name, runs]) => runs.map((r) => ({ name, wide, ...r })));
  const acts = await everything(true), all = flat(acts);
  await resize(170, 150);   // as small as somebody may make it
  all.push(...flat(await everything(false)));
  await resize(260, 280);
  for (const kind of ["owl", "fox", "fairy"]) expect(await run(`Promise.all(FRAMES.map((name) => { const i = new Image(); i.src = 'pictures/${kind}/' + name + '.png'; return i.decode().then(() => i.naturalWidth === 40); })).then((all) => all.every(Boolean))`), `the ${kind} can do all of it too`);
  console.log("  " + Object.entries(acts.report).map(([name, runs]) => `${name} ${runs[1].lasted.toFixed(1)} s`).join(", "));
  expect(all.length === 96 && all.every((r) => r.ended && r.lasted > 1 && r.lasted < 16), "everything it does there comes to an end");
  expect(all.every((r) => r.y === 0 && r.x >= 0 && r.x <= r.wide - 120 && r.left === 0 && r.shown), "and leaves it standing in its window, with everything put away");
  expect(acts.ready.length === 23 && acts.ready.every(([, ok]) => ok), "all the pictures for it are there");
  expect(await run("[...TRICKS, ...QUIET, 'land'].sort().join() === Object.keys(ACTS).sort().join() && Object.values(IN_MOOD).flat().every((name) => ACTS[name]) && Object.keys(IN_MOOD).every((mood) => MOODS[mood])"), "each of them can come up");
  await run("window.wall = document.createElement('div'), wall.style.cssText = 'position:fixed;inset:0;z-index:9;background:#fff;zoom:0.52', wall.append(Object.assign(copies[0].cloneNode(true), { hidden: true })), copies.forEach((c, i) => { c.style.cssText = `position:absolute;inset:auto;left:${10 + (i % 5) * 280}px;top:${10 + Math.floor(i / 5) * 300}px;width:${nest.window.innerWidth}px;height:${nest.window.innerHeight}px`, wall.append(c); }), document.body.append(wall)");
  await wait(300);
  writeFileSync(join(SHOTS, "20-acts.png"), Buffer.from((await call("Page.captureScreenshot", { clip: { x: 0, y: await run("scrollY"), width: 735, height: 470, scale: 1.92 } })).data, "base64"));
  await run("wall.remove()");
  // Which ones, and when
  expect(await run(`(() => { const real = pet, met = {}; for (const mood of ['content', 'grumpy', 'sleepy', 'daydreaming']) { met[mood] = new Set(); for (let i = 0; i < 60; i++) pet = { ...real, mood }, actUp(), met[mood].add(nest.act.name); finish(); } pet = real; return met.content.size === 12 && !met.content.has('sulk') && [...met.grumpy].join() === 'sulk' && [...met.sleepy].sort().join() === 'doze,tea' && [...met.daydreaming].sort().join() === 'dream,tea'; })()`), "what it does suits its mood");
  await run("nest.done = [], nest.lively = 0, live(), nest.window.clearTimeout(nest.life)");
  expect(await run("nest.act !== null && nest.lively > nestTime() + 13"), "it starts on something by itself, and then takes its time");
  await run("finish()");
  // Picking it up, and throwing a ball
  await run(`window.hold = (type, x, y) => $('visitor').dispatchEvent(new nest.window.PointerEvent(type, { clientX: x, clientY: y, pointerType: 'mouse', pointerId: 1, buttons: type === 'pointerup' ? 0 : 1, bubbles: true }));
    $('visitor').setPointerCapture = () => {}; put(0, 0); window.low = nest.window.innerHeight - 60`);
  await run("hold('pointerdown', 60, low), hold('pointermove', 63, low)");
  expect(await run("!nest.held && nest.y === 0"), "a click doesn't pick it up");
  await run("hold('pointermove', 120, low - 80)");
  expect(await run("nest.held && nest.x === 60 && nest.y === 80 && /hang[12].png$/.test($('visitor').firstElementChild.src)"), "dragging does");
  await run("hold('pointermove', 900, -900)");
  expect(await run("nest.x === nest.window.innerWidth - 120 && nest.y === nest.window.innerHeight - 120"), "but not out of its window");
  await run("nest.lively = 0, live(), nest.window.clearTimeout(nest.life)");
  expect(await run("nest.act === null"), "it does nothing else meanwhile");
  await run("hold('pointermove', 120, low - 60), hold('pointerup', 120, low - 60), $('visitor').click()");
  expect(await run("!nest.held && nest.act.name === 'land' && !$('visitor').classList.contains('bounce')"), "let go, it falls");
  expect(await until("nest.act === null && nest.y === 0 && pet.mood === 'happy'", 9), "lands on its feet, and liked it");
  await run("hold('pointerdown', 60, low); for (let i = 0; i < 9; i++) hold('pointermove', i % 2 ? 60 : 140, low - 50); hold('pointerup', 60, low - 50)");
  expect(await until("/dizzy[12].png$/.test($('visitor').firstElementChild.src)", 9), "shaken, it gets dizzy");
  await run("hold('pointerdown', 60, low), hold('pointermove', 120, low - 80), $('visitor').hidden = true, letGoOfIt()");
  expect(await run("!nest.held && nest.y === 0 && nest.act === null"), "called away in the middle of it, it is let go");
  await run("$('visitor').hidden = false, $('sketches').dispatchEvent(new nest.window.MouseEvent('click', { clientX: 200, clientY: 40 }))");
  expect(await run("nest.act.name === 'ball' && nest.act.ball.thrown"), "a click on the wall throws a ball");
  await run("$('sketches').dispatchEvent(new nest.window.MouseEvent('click', { clientX: 60, clientY: 40 }))");
  expect(await run("nest.act.ball.x === 42 && $('things').children.length === 1"), "another click throws the same one");
  expect(await until("nest.act === null", 14), "which it brings to an end");
  await run("nest.lively = 1e9, nest.life = nest.window.setTimeout(live, 1500), nest.game = nest.window.setInterval(playWithCursor, 100)");
  await run("for (let i = 0; i < 3; i++) sketch(), nest.sketches.at(-1).cells = 101; redraw()");
  expect((await run("new Set(nest.sketches.map((s) => s.shelf)).size")) === 3, "its drawings don't cover each other");
  await portrait("20-hop");
  await run("sketch(), nest.sketches.at(-1).cells = 101, redraw()");
  expect((await run("nest.sketches.length")) === 3, "the oldest makes room for a new one");
  const spot = "const s = nest.sketches[0], b = $('sketches').getBoundingClientRect();";
  await run(`(() => { ${spot} $('sketches').dispatchEvent(new nest.window.MouseEvent('click', { clientX: b.left + ((s.x + 4) / 52) * b.width, clientY: b.top + ((s.y + 4) / 56) * b.height })); })()`);
  expect((await run("nest.sketches.length")) === 2 && (await until("pet.mood === 'happy' && $('visitor').firstElementChild.src.endsWith('happy.png')")), "finding one takes it down, and pleases the pet");
  expect(await run("SKETCHES.every((s) => s.rows.every((r) => r.length === 9 && [...r].every((c) => c === '_' || s[c])))"), "every drawing is in order");
  await run("pet.reminders.forEach((r) => change({ remove: r.id }))");   // whatever is due by now
  await until("pet.reminders.length === 0");
  await run("change({ add: { text: 'Stretch', at: localSeconds() + 60, repeat: 0, important: true } })");
  await until("pet.reminders.some((r) => r.text === 'Stretch')");
  pet.stdin.write(`{"time":${await run("localSeconds()")}}\n!skip 70\n`);
  expect(await until("pet.hop === 2 && $('visitor').hidden && $('nestNote').textContent === 'Pip went home to tell you: Stretch'", 9), "for a reminder it goes home, and the window says which");
  await portrait("21-reminder");
  pet.stdin.write("!tap 180 295\n");
  expect(await until("pet.hop === 1 && !$('visitor').hidden && $('nestNote').textContent === ''", 9), "and it comes back once that is done");
  await until("nestTime() > 2");
  await run("$('visitor').click(); window.floating = nest.window; pet = { ...pet, hop: 0 }; showHop()");
  expect(await until("nest === null && floating.closed && document.getElementById('nest').hidden && document.getElementById('nest').parentNode === document.body") && (await until("pet.hop === 0 && !document.getElementById('startHop').hidden")), "called home on its own screen, the window closes");
  await run("startHop()");
  await until("nest && pet.hop === 1");
  await click("endHop");
  expect(await until("nest === null && pet.hop === 0") && petLog.includes("the window closed"), "it can be sent home and asked over again");

  // The cursor in that window, which the pet's own mouse moves here as it would in Windows
  pet.stdin.write("!computer 1\n!skip 60\n");
  await run(WATCH);
  await run("startHop()");
  await run("for (const hop of [1, 0]) pet = { ...pet, hop }, showHop()");
  expect(await until("nest && pet.hop === 1 && pet.computer"), "late news of the window before doesn't close a new one");
  await run(`window.at = { x: 190, y: 150, out: false, trail: [] };
    window.point = (type, more = {}) => (type === 'pointerleave' ? nest.window.document.documentElement : nest.window.document).dispatchEvent(new nest.window.PointerEvent(type, { clientX: at.x, clientY: at.y, pointerType: 'mouse', bubbles: true, ...more }));
    window.nudge = (x, y) => { at.x += x, at.y += y, at.trail.push([at.x, at.y]); if (!at.out && !at.deaf) point('pointermove'); }`);
  await run("$('nest').style.cssText = 'inset:auto;left:0;top:0;width:260px;height:280px', null");
  await resize(260, 280);
  await run("finish(), nest.lively = 1e9; perform('juggle'), point('pointermove'), nest.cursor.since -= 9, playWithCursor()");
  expect(await run("nest.act.name === 'juggle' && nest.pull === null"), "it finishes a trick before it comes over");
  await run("perform('tea'), playWithCursor()");
  expect(await run("nest.act === null"), "but puts its tea down at once");
  await run("nest.cursor = null, put(0)");
  await run("point('pointermove', { pointerType: 'touch' })");
  expect(await run("nest.cursor === null"), "a finger isn't a cursor");
  await run("change({ set: { activity: 0 } })");
  await until("pet.pace === 0");
  await run("point('pointermove'), nest.cursor.since -= 9");
  await wait(2500);
  expect(await run("nest.pull === null && nest.x > 60"), "at 0 it only comes to look at the cursor");
  await run("change({ set: { activity: 5 } }), put(0)");
  await until("pet.pace === 100");
  await run("nest.cursor.moved -= 9, nest.cursor.yours -= 200");
  await wait(1200);
  expect(await run("nest.pull === null && nest.x === 0"), "and a cursor nobody has touched for minutes is left alone, so the computer can lock itself");
  await run("nest.cursor = null, nest.rested = 0, at.trail = [], point('pointermove'), window.began = nestTime()");
  expect((await until("nest.pull !== null && nest.x > 60 && $('visitor').firstElementChild.src.endsWith('mischievous.png')", 9)) && (await logs("pulls the cursor")), "one that has come to rest in its window is grabbed");
  const wait1 = await run("nestTime() - began");
  expect(await until("getComputedStyle($('nest')).cursor === 'grabbing' && at.trail.length > 60"), "the pointer shows that it is held");
  expect(await run("$('visitor').firstElementChild.src.endsWith('arms.png') && at.y < petTop() + 20"), "and the pet carries it above its head");
  await run("window.pin = document.createElement('div'), pin.textContent = '\u{1F446}', pin.style.cssText = `position:absolute;left:${at.x - 8}px;top:${at.y}px;font-size:22px`, $('nest').append(pin)");
  await portrait("29-tugging");
  await run("pin.remove()");
  expect((await until("nest.pull === null", 12)) && (await logs("lets go of the cursor")), "and let go again");
  const held = await run("nest.let - began"), trail = await run("at.trail"), wide = await run("nest.window.innerWidth"), high = await run("nest.window.innerHeight");
  const turns = trail.map(([x]) => (x < 70 ? 0 : x > wide - 70 ? 1 : null)).filter((side) => side !== null).filter((side, i, all) => i && side !== all[i - 1]).length;
  console.log(`  grabbed after ${wait1.toFixed(1)} s, for ${(held - wait1).toFixed(1)} s, ${turns} times across, x ${Math.min(...trail.map(([x]) => x))} to ${Math.max(...trail.map(([x]) => x))}, y ${Math.min(...trail.map(([, y]) => y))} to ${Math.max(...trail.map(([, y]) => y))}, in a window of ${wide} by ${high}`);
  expect(held - wait1 > 6 && held - wait1 <= 10 && turns >= 3, "after 7 to 10 seconds of running to and fro with it");
  expect(trail.every(([x, y]) => x >= 45 && x <= wide - 45 && y >= 45 && y <= high - 45), "always inside the window");
  expect(await run("nest.rested > nestTime() + 8 && nest.cursor.yours < began + 1"), "then it takes a break, and doesn't mistake its own pulling for you");
  const again = async () => {   // without waiting for the breaks it takes
    pet.stdin.write("!skip 7\n");
    await run("nest.rested = 0, at.out = false, at.trail = [], point('pointermove'), nest.cursor.since -= 5");
    return until("nest.pull?.x !== undefined && at.trail.length > 12", 9);
  };
  expect(await again(), "after a break it does so again");
  await run("at.out = true, point('pointerleave')");
  await wait(250);
  const moves = await run("at.trail.length");
  await wait(600);
  expect((await run("nest.cursor === null && nest.pull === null")) && (await run("at.trail.length")) === moves, "once the cursor has left the window, nothing moves it");
  await again();
  await run("at.deaf = true, window.sofar = at.trail.length");
  await until("nest.pull === null");
  await wait(500);
  const lost = await run("at.trail.slice(sofar - 1)"), strayed = Math.hypot(lost.at(-1)[0] - lost[0][0], lost.at(-1)[1] - lost[0][1]);
  console.log(`  goes ${strayed.toFixed(0)} pixels without seeing the cursor follow`);
  expect(strayed < 100, "if the cursor stops following, for example under another window, it lets go within half a second");
  await run("at.deaf = false");
  await again();
  await run("at.x += Math.sign(at.x - nest.pull.x) * 90, point('pointermove')");
  expect(await until("nest.pull === null && pet.mood === 'happy'"), "pulling back harder wins, which it likes");
  await again();
  await run("point('pointerdown', { buttons: 1 })");
  expect(await run("nest.pull === null"), "a click makes it let go");
  await click("endHop");
  await until("nest === null && pet.hop === 0");
  expect((await run("crowd")) === 1, "and on the computer too, it was only ever in one place");
  pet.stdin.write("!computer 0\n");

  const before = await run("world.connects");
  await run("world.reach = false; world.drop()");
  expect(await until("document.getElementById('status').textContent.startsWith('Lost Pip')"), "a lost connection is noticed");
  await wait(3500);
  await run("world.reach = true");
  expect(await until(on, 9), "and comes back by itself");
  expect((await run("world.connects")) === before + 1, "with a single connection");
  for (let i = 0; i < 25; i++) await run(`change({ add: { text: "Number ${i} with some words to make it long enough", at: localSeconds() + 9000 + ${i}, repeat: 0 } })`);
  expect(await until("document.getElementById('problem').textContent.includes('20 reminders') && pet.reminders.length === 20"), "a full list says so");
  await run("window.kept = pet; pet = { ...pet, tasks: undefined, treats: undefined, growth: undefined, set: { ...pet.set, alarm: undefined, activity: undefined, forward: 1, volume: undefined, signs: undefined, birthday: undefined, south: undefined }, focus: undefined, name: undefined, hiding: undefined, tag: undefined, letters: undefined, weather: undefined, hop: undefined, animal: undefined, pets: undefined }; show()");
  expect((await run("document.getElementById('today').hidden && document.getElementById('growth').hidden && document.getElementById('activityLabel').hidden && !document.getElementById('forwardLabel').hidden && document.getElementById('forward').value === '1' && document.getElementById('yearly').hidden && document.getElementById('play').hidden && document.getElementById('doodles').hidden && document.getElementById('weather').hidden && document.getElementById('hop').hidden && document.getElementById('volumeLabel').hidden && [...document.querySelectorAll('.animals:not(#kinds), #intro, #pets')].every((e) => e.hidden)")) && !(await run("document.getElementById('alarmOn').checked")), "an older pet still works with the page");
  await run("pet = kept; show()");
  await run("document.getElementById('pets').open = true");
  await run(petRow(0, "Remove") + ".click()");
  await run(petRow(0, "Remove for good") + ".click()");
  expect(await until("pet.pets.length === 0 && !document.getElementById('intro').hidden && !document.querySelector('[data-step=parcel]').hidden && document.getElementById('keepShut').hidden && document.getElementById('naming').hidden && document.getElementById('portrait').classList.contains('gone') && document.getElementById('status').textContent === 'Somebody new is on the way'"), "when the last pet has gone, the next parcel is there at once");
  const chores = await run("pet.tasks.length + pet.reminders.length");
  const came = await moveIn("dragon", "Basil");
  expect(came && chores > 0 && (await run(`document.getElementById('tips').children.length === 3 && pet.pets.length === 1 && pet.tasks.length + pet.reminders.length === ${chores}`)), "a first pet explains itself, and the tasks are still there");
  await run("scrollTo(0, 0)");
  await shoot("27-hello");
  await click("metIt");
  await wait(500);
  await click("disconnect");
  await wait(1500);
  expect(!(await run(on)) && (await text("status")) === "Not connected", "disconnect stays disconnected");

  await click("connect");
  await until(on);
  const freshButton = (i) => `document.querySelectorAll('#fresh button')[${i}]`;
  await run("document.getElementById('pets').open = true");
  await run(freshButton(0) + ".click()");
  expect(await run(`${freshButton(0)}.textContent === 'Keep everything' && document.activeElement === ${freshButton(0)} && document.querySelector('#fresh p').textContent.includes('Wi-Fi password')`), "starting fresh says what goes");
  await run("document.getElementById('fresh').scrollIntoView({ block: 'center' })");
  await shoot("30-fresh");
  await run(freshButton(1) + ".click()");
  expect(await run(`${freshButton(1)}.textContent === 'Keep everything' && document.querySelector('#fresh p').textContent.includes('no way back')`), "and asks again, with the buttons swapped");
  await run(freshButton(1) + ".click()");
  await wait(300);
  expect((await run("document.querySelectorAll('#fresh button').length")) === 1 && (await run("pet.pets.length")) === 1 && !petLog.includes("starts fresh"), "a double click only gets as far as keeping everything");
  for (const i of [0, 1, 0]) await run(freshButton(i) + ".click()");
  expect((await until("document.getElementById('problem').textContent.startsWith('All clear.') && document.getElementById('status').textContent === 'Not connected'")) && (await logs("cleared, restarting")), "after a second yes, everything goes, and the page says how to connect again");
  await run("scrollTo(0, 0)");
  await shoot("31-all-clear");
  await wait(500);
  await click("connect");
  expect((await until("pet?.pets.length === 0 && !document.querySelector('[data-step=parcel]').hidden")) && (await run("pet.tasks.length + pet.reminders.length === 0 && pet.name === '' && pet.set.brightness === 100 && pet.set.birthday === 0 && pet.set.activity === 5 && !pet.weather?.network")), "then a parcel waits, as on the first day");
  await moveIn("dragon", "Basil");
  await click("metIt");

  await fresh();
  expect(await until("document.getElementById('portrait').src.endsWith('/dragon/asleep.png') && document.getElementById('portrait').naturalWidth === 40"), "next time, the page remembers which animal lives here");
  await shoot("22-dragon-asleep");
  pet.stdin.write('{"add":{"te');
  await wait(200);
  await click("connect");
  expect(await until(on), "a message cut off by closing an earlier page doesn't stop the next one");
  expect(await run("document.getElementById('problem').hidden"), "or show up as a problem");
  expect(await until("document.getElementById('portrait').src.endsWith('/owl/content.png')"), "and it shows the pet it finds, if that is another one");

  await fresh();
  await click("cable");
  expect(await until(on), "the page works over the cable too");
  expect((await text("status")) === "Deskpet is content", "and ignores the pet's log lines");

  await call("Emulation.setDeviceMetricsOverride", { width: 390, height: 1200, deviceScaleFactor: 1, mobile: true });
  await call("Emulation.setEmulatedMedia", { features: [{ name: "prefers-color-scheme", value: "dark" }] });
  await wait(200);
  expect(await run("document.documentElement.scrollWidth <= innerWidth"), "nothing spills off a phone screen");
  await click("newPet");
  await click("openParcel");
  await run("document.querySelector('#kinds button[value=dragon]').click()");
  expect(await run("document.documentElement.scrollWidth <= innerWidth && document.getElementById('petName').offsetWidth > 250"), "nor does naming a pet");
  await shoot("28-phone-name");
  await run("goTo(null)");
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
