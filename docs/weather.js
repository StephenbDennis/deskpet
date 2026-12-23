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
let found = [];   // towns from the last search

const isFahrenheit = () => ["US", "LR", "KY", "BS", "BZ", "PW", "FM", "MH"].includes(new Intl.Locale(navigator.language).maximize().region);
const townText = (town) => [...new Set([town.name, town.admin1, town.country].map((part) => plain(part ?? "")))].filter(Boolean).join(", ").slice(0, 60) || "Here";

let picked = null;   // the degrees somebody chose, until the pet says so too

function showWeather() {
  const w = pet.weather;
  $("weather").hidden = !w;   // it had no Wi-Fi before version 0.19
  if (!w) return;
  if (w.fahrenheit === picked) picked = null;
  const ready = Boolean(w.network && w.place);
  $("weatherNow").textContent = STATES[w.state] ? say(STATES[w.state])
    : w.sky ? `${w.sky}, ${w.warm}°${w.fahrenheit ? "F" : "C"} in ${w.place}. Checked at ${clockText(w.checked)}.`
    : ready ? say("% will check the weather soon.") : say("Give % your Wi-Fi and a town, and its windows show the real weather.");
  $("weatherButtons").hidden = !ready;
  if ($("weatherForm").contains(document.activeElement)) return;
  $("network").value ||= w.network;
  $("town").value ||= w.place;
  $("password").placeholder = w.network ? "Saved" : "";
  $("degrees").value = Number(picked ?? (ready || w.place ? w.fahrenheit : isFahrenheit()));
}

const clockText = (seconds) => new Date(seconds * 1000).toLocaleTimeString([], { timeZone: "UTC", hour: "2-digit", minute: "2-digit" });

async function findTowns() {
  const name = $("town").value.trim();
  found = [];
  $("towns").hidden = $("townsLabel").hidden = true;
  if (name.length < 2) return problem("Type the name of a town first.");
  problem("");
  try {
    const answer = await fetch(`${SEARCH}?name=${encodeURIComponent(name.split(",")[0])}&count=8&format=json`, { credentials: "omit", referrerPolicy: "no-referrer" });
    if (!answer.ok) throw new Error(answer.status);
    found = (await answer.json()).results ?? [];
  } catch {
    return problem("The town search didn’t answer. Try again in a moment.");
  }
  if (!found.length) return problem("No town by that name was found. Try a bigger one nearby.");
  $("towns").replaceChildren(...found.map((town, i) => new Option(townText(town), i)));
  $("towns").hidden = $("townsLabel").hidden = found.length === 1;
  if (found.length === 1) $("town").value = townText(found[0]);
}

$("findTown").onclick = findTowns;
$("town").oninput = () => {
  found = [];
  $("towns").hidden = $("townsLabel").hidden = true;
};
$("towns").onchange = () => ($("town").value = townText(found[$("towns").value]));

$("weatherForm").onsubmit = async (event) => {
  event.preventDefault();
  const saved = pet.weather, network = $("network").value, password = $("password").value, wanted = { fahrenheit: $("degrees").value === "1" };
  if (new TextEncoder().encode(network).length > 32) return problem("A Wi-Fi name has 32 letters at most.");
  if (password && (password.length < 8 || password.length > 63)) return problem("A Wi-Fi password has 8 to 63 letters.");
  if (network !== saved.network || password) Object.assign(wanted, { network, password });
  if ($("town").value.trim() !== saved.place) {
    if (!found.length) {
      await findTowns();
      if (found.length !== 1) return found.length && problem("There are a few places by that name. Pick yours, then save.");
    }
    const town = found[found.length > 1 ? $("towns").value : 0];
    const round = (degrees) => Math.round(degrees * 10) / 10;   // about 10 km, which is near enough
    Object.assign(wanted, { place: townText(town), lat: round(town.latitude), lon: round(town.longitude) });
  }
  change({ weather: wanted });
  $("password").value = "";
  $("towns").hidden = $("townsLabel").hidden = true;
  if (wanted.place) $("town").value = wanted.place;
  document.activeElement?.blur();
};
$("degrees").onchange = () => {
  picked = $("degrees").value === "1";
  change({ weather: { fahrenheit: picked } });
};
$("checkWeather").onclick = () => change({ weather: { now: true } });
$("forgetWeather").onclick = () => {
  change({ weather: { forget: true } });
  for (const id of ["network", "password", "town"]) $(id).value = "";
};
