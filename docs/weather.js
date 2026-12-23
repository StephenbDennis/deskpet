// Wi-Fi and a place, for the weather in the pet's windows. The town search is the only
// thing this page ever sends anywhere but to the pet.

const SEARCH = "https://geocoding-api.open-meteo.com/v1/search";
const STATES = {   // as in firmware/src/board.h
  1: "% is checking the weather…",
  3: "% couldn’t find that Wi-Fi network. It only sees 2.4 GHz networks, and the name must match exactly.",
  4: "The Wi-Fi password was refused. Type it again.",
  5: "The Wi-Fi works, but the weather service didn’t answer. % will try again.",
  6: "% was too short of memory to check. It will try again.",
};
let found = [];      // towns from the last search
let lookup = 0;      // counts the searches, so that a slow answer to an old one is dropped
let known = null;    // what the pet last said about its weather, also while it can't be reached
let forgetting = false;   // until the pet says that it has forgotten
let parcel = null;   // { wanted, sent }: details on their way to the pet

const isFahrenheit = () => ["US", "LR", "KY", "BS", "BZ", "PW", "FM", "MH"].includes(new Intl.Locale(navigator.language).maximize().region);
const townText = (town) => [...new Set([town.name, town.admin1, town.country].map((part) => plain(part ?? "")))].filter(Boolean).join(", ").slice(0, 60) || "Here";

let picked = null;   // the degrees somebody chose, until the pet says so too

const townNote = (text) => ($("townNote").textContent = text);

function showWeather() {
  const w = (known = pet.weather ?? null);
  $("weather").hidden = !w;   // it had no Wi-Fi before version 0.19
  if (!w) return;
  if (w.fahrenheit === picked) picked = null;
  deliver();
  const ready = Boolean(w.network && w.place);
  $("weatherNow").textContent = STATES[w.state] ? say(STATES[w.state])
    : w.sky ? `${w.sky}, ${w.warm}°${w.fahrenheit ? "F" : "C"} in ${w.place}. Checked at ${clockText(w.checked)}.`
    : ready ? say("% will check the weather soon.") : say("Give % your Wi-Fi and a town, and its windows show the real weather.");
  $("weatherButtons").hidden = !ready;
  if (!w.network && !w.place) forgetting = false;
  if (parcel || forgetting || $("weatherForm").contains(document.activeElement)) return;
  $("network").value ||= w.network;
  $("town").value ||= w.place;
  $("password").placeholder = w.network ? "Saved" : "";
  $("degrees").value = Number(picked ?? (ready || w.place ? w.fahrenheit : isFahrenheit()));
}

function showLostWeather() {   // the form stays usable: finding a town doesn't take a pet
  $("weatherNow").textContent = say("% can’t be reached right now. You can still fill this in.");
  $("weatherButtons").hidden = true;
  if (parcel) parcel.sent = false;
}

// Passes the details on, now or as soon as the pet is back, and checks that they arrived.
function deliver() {
  if (!parcel) return;
  const { wanted, sent } = parcel;
  if (!pet) return townNote(say("Ready. % gets this as soon as it is back."));
  if (sent) {
    if ((wanted.network ?? known.network) !== known.network || (wanted.place ?? known.place) !== known.place) return;
    parcel = null;
    $("password").value = "";
    return townNote(say("% has it."));
  }
  const mine = parcel;
  mine.sent = true;
  townNote(say("Passing it on to %…"));
  send({ weather: wanted }).catch(() => (mine.sent = false));   // then it goes along once the pet is back
}

function weatherRefused() {   // the pet said what is wrong with it
  if (!parcel?.sent) return;
  parcel = null;
  townNote("");
}

const clockText = (seconds) => new Date(seconds * 1000).toLocaleTimeString([], { timeZone: "UTC", hour: "2-digit", minute: "2-digit" });

function forgetTowns() {
  found = [];
  lookup++;
  $("towns").hidden = $("townsLabel").hidden = true;
}

// "Springfield, Illinois" or "Paris, US" narrows it down, if that leaves any.
function narrowed(towns, rest) {
  const words = rest.map((part) => plain(part).toLowerCase()).filter(Boolean);
  const fits = towns.filter((town) => words.every((word) => [town.admin1, town.admin2, town.country, town.country_code].some((part) => plain(part ?? "").toLowerCase().startsWith(word))));
  return (fits.length ? fits : towns).slice(0, 8);
}

async function findTowns() {   // between this page and the search alone; the pet has no part in it
  const [name, ...rest] = $("town").value.split(",").map((part) => part.trim());
  forgetTowns();
  if (name.length < 2) return townNote("Type the name of a town first.");
  const mine = lookup;
  townNote(`Looking for ${name}…`);
  let towns;
  try {
    const answer = await fetch(`${SEARCH}?name=${encodeURIComponent(name)}&count=${rest.length ? 50 : 8}&format=json`, { credentials: "omit", referrerPolicy: "no-referrer", signal: AbortSignal.timeout(10000) });
    if (!answer.ok) throw new Error(answer.status);
    towns = (await answer.json()).results ?? [];
  } catch {
    if (mine === lookup) townNote(navigator.onLine ? "The town search didn’t answer. Try again in a moment. If that doesn’t help, something in this browser may be blocking open-meteo.com." : "This computer is offline, so the town can’t be looked up.");
    return;
  }
  if (mine !== lookup) return;   // the name has changed since
  if (!towns.length) return townNote("No town by that name was found. Try a bigger one nearby.");
  found = narrowed(towns, rest);
  $("towns").replaceChildren(...found.map((town, i) => new Option(townText(town), i)));
  $("towns").hidden = $("townsLabel").hidden = found.length === 1;
  if (found.length === 1) $("town").value = townText(found[0]);
  townNote(found.length === 1 ? `Found ${townText(found[0])}. Press Save to use it.` : "There are a few places by that name. Pick yours, then save.");
}

$("findTown").onclick = findTowns;
$("town").oninput = () => {
  forgetTowns();
  townNote("");
};
$("towns").onchange = () => {
  $("town").value = townText(found[$("towns").value]);
  townNote("Press Save to use it.");
};

$("weatherForm").onsubmit = async (event) => {
  event.preventDefault();
  const network = $("network").value, password = $("password").value, wanted = { fahrenheit: $("degrees").value === "1" };
  if (new TextEncoder().encode(network).length > 32) return townNote("A Wi-Fi name has 32 letters at most.");
  if (password && (password.length < 8 || password.length > 63)) return townNote("A Wi-Fi password has 8 to 63 letters.");
  if (network !== known.network || password) Object.assign(wanted, { network, password });
  if ($("town").value.trim() !== known.place) {
    if (!found.length) {
      await findTowns();
      if (found.length !== 1) return;   // it says why
    }
    const town = found[found.length > 1 ? $("towns").value : 0];
    const round = (degrees) => Math.round(degrees * 10) / 10;   // about 10 km, which is near enough
    Object.assign(wanted, { place: townText(town), lat: round(town.latitude), lon: round(town.longitude) });
  }
  problem("");
  forgetTowns();
  if (wanted.place) $("town").value = wanted.place;
  document.activeElement?.blur();
  parcel = { wanted, sent: false };
  forgetting = false;
  deliver();
};
$("degrees").onchange = () => {
  picked = $("degrees").value === "1";
  if (pet) change({ weather: { fahrenheit: picked } });
};
$("checkWeather").onclick = () => change({ weather: { now: true } });
$("forgetWeather").onclick = () => {
  parcel = null;
  forgetting = true;
  forgetTowns();
  townNote("");
  change({ weather: { forget: true } });
  for (const id of ["network", "password", "town"]) $(id).value = "";
};
