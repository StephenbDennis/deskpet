// Drawings of 40 x 40 cells in 8 colours, which go both ways. Two cells make one
// character, as in firmware/src/pet/doodle.h.

const CELLS = 40;
const COLOURS = ["#fdf3e3", "#3a261c", "#e2506f", "#f0a63c", "#ffd45e", "#62b35c", "#5a8fd6", "#7a5cc0"];
const COLOUR_NAMES = ["Rubber", "Brown", "Red", "Orange", "Yellow", "Green", "Blue", "Purple"];
const LETTERS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";

const drawing = new Uint8Array(CELLS * CELLS);
let colour = 1;
let lastCell = null;   // while a line is being drawn

const packed = (cells) => Array.from({ length: cells.length / 2 }, (_, i) => LETTERS[cells[i * 2] * 8 + cells[i * 2 + 1]]).join("");
const unpacked = (text) => [...text].flatMap((c) => [LETTERS.indexOf(c) >> 3, LETTERS.indexOf(c) & 7]);

function paint(canvas, cells) {
  const g = canvas.getContext("2d");
  cells.forEach((c, i) => {
    g.fillStyle = COLOURS[c];
    g.fillRect(i % CELLS, Math.floor(i / CELLS), 1, 1);
  });
}

function dab(x, y) {
  const wide = colour ? 0 : 1;   // the rubber is wider
  for (let j = y - wide; j <= y + wide; j++)
    for (let i = x - wide; i <= x + wide; i++)
      if (i >= 0 && i < CELLS && j >= 0 && j < CELLS) drawing[j * CELLS + i] = colour;
}

function drawTo(event) {
  const box = $("pad").getBoundingClientRect();
  const x = Math.floor(((event.clientX - box.left) / box.width) * CELLS), y = Math.floor(((event.clientY - box.top) / box.height) * CELLS);
  const from = lastCell ?? { x, y }, steps = Math.max(Math.abs(x - from.x), Math.abs(y - from.y), 1);
  for (let i = 0; i <= steps; i++) dab(Math.round(from.x + ((x - from.x) * i) / steps), Math.round(from.y + ((y - from.y) * i) / steps));
  lastCell = { x, y };
  paint($("pad"), drawing);
}

$("pad").addEventListener("pointerdown", (event) => {
  $("pad").setPointerCapture(event.pointerId);
  lastCell = null;
  drawTo(event);
});
$("pad").addEventListener("pointermove", (event) => lastCell && event.buttons && drawTo(event));
for (const end of ["pointerup", "pointercancel"]) $("pad").addEventListener(end, () => (lastCell = null));

for (const i of [1, 2, 3, 4, 5, 6, 7, 0]) {
  const swatch = document.createElement("button");
  swatch.type = "button";
  swatch.className = "swatch";
  swatch.style.background = COLOURS[i];
  swatch.title = COLOUR_NAMES[i];
  swatch.setAttribute("aria-label", COLOUR_NAMES[i]);
  swatch.setAttribute("aria-pressed", i === colour);
  swatch.onclick = () => {
    colour = i;
    for (const other of $("swatches").children) other.setAttribute("aria-pressed", other === swatch);
  };
  $("swatches").append(swatch);
}

function clearPad() {
  drawing.fill(0);
  paint($("pad"), drawing);
}
$("clearPad").onclick = clearPad;
$("sendDoodle").onclick = () => {
  if (drawing.every((c) => !c)) return problem("There is nothing on the paper yet.");
  if (pet.letters >= 3) return problem(say("% is still holding 3 doodles that nobody has opened. Try again later."));
  change({ doodle: packed(drawing) });
  clearPad();
};

function showDoodles() {
  $("doodles").hidden = pet.letters === undefined;   // it had no paper before version 0.18
  $("lettersWaiting").textContent = pet.letters
    ? say(`% is holding ${pet.letters === 1 ? "a doodle" : `${pet.letters} doodles`} for whoever taps it.`)
    : say("% will hold your doodle until somebody taps it. The last one opened hangs in the Playroom.");
}

function showReceived(text) {   // what was drawn on the pet's own screen
  if (!/^[\w-]{800}$/.test(text)) return;
  $("received").hidden = false;
  paint($("fromPet"), unpacked(text));
}

paint($("pad"), drawing);
