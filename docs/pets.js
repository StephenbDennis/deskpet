// Who lives here: a parcel brings each new pet, and up to three stay. One is out at a time.

const TIPS = ["Stroke it any time. It is fine alone, too.", "Swipe sideways on its screen to see its other rooms.", "Swipe down from the top of its screen for settings."];
const IDEAS = { owl: ["Hoot", "Archie", "Luna", "Olive"], fox: ["Rusty", "Maple", "Ember", "Copper"], dragon: ["Basil", "Spark", "Cinder", "Moss"], fairy: ["Clover", "Willow", "Fern", "Pip"] };

let arriving = null;    // while a new pet moves in: { step, first, animal, sent }
let asked = null;     // the one that may have to go, until somebody is sure

const faceOf = (kind, size) => Object.assign(new Image(size, size), { src: `pictures/${kind}/content.png`, alt: "" });

function press(label, onclick, look = "") {
  return Object.assign(document.createElement("button"), { type: "button", textContent: label, className: look, onclick });
}

function goTo(step) {
  arriving = step ? { ...arriving, step } : null;
  problem("");
  showPets();
}

for (const [kind, [name]] of Object.entries(ANIMALS)) {
  const button = press("", () => {
    arriving.animal = kind;
    goTo("name");
    $("petName").focus();
  });
  button.value = kind;
  button.append(faceOf(kind, 80), name);
  $("kinds").append(button);
}

$("openParcel").onclick = () => goTo("who");
$("keepShut").onclick = () => goTo(null);
$("backToParcel").onclick = () => goTo("parcel");
$("backToKinds").onclick = () => goTo("who");
$("metIt").onclick = () => goTo(null);
$("idea").onclick = () => {
  const ideas = IDEAS[arriving.animal];
  $("petName").value = ideas[(ideas.indexOf($("petName").value) + 1) % ideas.length];
};
$("introName").onsubmit = (e) => {
  e.preventDefault();
  const name = plainName($("petName").value);
  if (!name) return;
  arriving.sent = { name, before: pet.pets.length };
  change({ adopt: { animal: arriving.animal, name } });
};
$("newPet").onclick = () => {
  $("petName").value = "";
  goTo("parcel");
  $("intro").scrollIntoView({ block: "center" });
};

function showPet({ id, name, animal: kind, days, out }) {
  const item = document.createElement("li"), words = document.createElement("div"), small = document.createElement("small");
  const known = name || "Deskpet";
  words.textContent = known;
  small.textContent = `${days <= 1 ? "New here" : `${days} days together`}${out ? ", out now" : ""}`;
  words.append(small);
  item.append(faceOf(kind, 60), words);
  if (asked === id) {
    small.textContent = "Its name, days, tricks and clothes go for good. Tasks and reminders stay.";
    item.append(press("Keep", () => ((asked = null), showPets())), press("Remove for good", () => ((asked = null), change({ sendOff: id })), "alert"));
    return item;
  }
  const remove = press("Remove", () => ((asked = id), showPets()));
  remove.setAttribute("aria-label", `Remove ${known}`);
  if (!out) {
    const call = press("Call", () => change({ call: id }));
    call.setAttribute("aria-label", `Call ${known}`);
    item.append(call);
  }
  item.append(remove);
  return item;
}

function showPets() {
  const all = pet?.pets;
  $("pets").hidden = !all;      // there was only one before version 0.25
  if (!all) return void ($("intro").hidden = true);
  if (!all.length) arriving ??= { step: "parcel", first: true };
  else if (arriving?.first && !arriving.sent) arriving = null;      // somebody opened it on the pet itself
  if (arriving?.step === "name" && arriving.sent && all.length > arriving.sent.before) arriving.step = "hello";
  $("intro").hidden = !arriving;
  for (const step of document.querySelectorAll("#intro > [data-step]")) step.hidden = step.dataset.step !== arriving?.step;
  $("keepShut").hidden = !all.length;
  if (arriving?.animal) $("insider").src = `pictures/${arriving.animal}/content.png`;
  if (arriving?.step === "hello") {
    $("helloName").textContent = say("Hello! I’m %.");
    $("tips").replaceChildren(...(arriving.first ? TIPS : []).map((tip) => Object.assign(document.createElement("li"), { textContent: tip })));
  }
  $("petList").replaceChildren(...all.map(showPet));
  const full = all.length >= pet.most;
  $("newPet").disabled = full || Boolean(arriving);
  $("fresh").hidden = pet.set.activity === undefined;   // it couldn’t forget before version 0.26
  $("petsNote").textContent = full ? "Three is a full house. Remove one to make room for another." : "One pet is out at a time. The others rest, and keep everything they have.";
}

// ---------------------------------------------------------------- everything from the beginning

function askFresh(step) {   // twice, with the buttons the other way round
  const box = $("fresh"), keep = press("Keep everything", () => askFresh(0)), text = document.createElement("p");
  if (!step) return box.replaceChildren(press("Start fresh", () => askFresh(1)));
  text.textContent = say(step === 1 ? "This clears every pet, task, reminder and drawing, all settings, the Wi-Fi password and the paired computers. Then a new parcel arrives, as on the first day." : "There is no way back. Really clear everything on %?");
  const go = press(step === 1 ? "Clear everything" : "Yes, clear it all", () => (step === 1 ? askFresh(2) : (askFresh(0), change({ fresh: "everything" }))), "alert");
  box.replaceChildren(text, ...(step === 1 ? [keep, " ", go] : [go, " ", keep]));
  keep.focus();
}
askFresh(0);

function startedFresh() {   // to the pet, this computer is a stranger now
  nest?.window.close();
  $("disconnect").onclick();
  called = "Deskpet";
  animal = "owl";
  show();
  problem("All clear. Deskpet is starting again, with a parcel. Before you connect this computer again, remove Deskpet in Windows’ Bluetooth settings and pair it once more.");
}
