// Checks the pet's secure connection against websites that behave, and ones that don't.
// They all run on this computer.
//
// Run:  cd firmware && pio run -e sim-secure && node ../tests/secure.mjs
// (or name another build of the program as the first argument)
import { execFile, execFileSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { connect, createServer as plainServer } from "node:net";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { createServer } from "node:tls";
import { X509Certificate } from "node:crypto";

const PROGRAM = process.argv[2] ?? new URL("../firmware/.pio/build/sim-secure/program", import.meta.url).pathname;
const HERE = mkdtempSync(join(tmpdir(), "deskpet-secure-")), at = (name) => join(HERE, name);
let failed = 0;
const expect = (ok, what, got) => (console.log(`${ok ? "PASS" : `FAIL  (${JSON.stringify(got)})`}  ${what}`), ok || failed++);

// ---------------------------------------------------------------- certificates of its own

const openssl = (...words) => execFileSync("openssl", words, { cwd: HERE, stdio: "pipe" });
const parts = (der, start, end) => {   // the pieces of one level of a certificate
  const list = [];
  for (let i = start; i < end;) {
    let size = der[i + 1], from = i + 2;
    if (size & 0x80) for (let n = size & 0x7f, k = (size = 0); k < n; k++) size = size * 256 + der[from++];
    list.push({ whole: der.subarray(i, from + size), from, end: from + size });
    i = from + size;
  }
  return list;
};
function root(name) {
  openssl("req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:secp384r1", "-nodes", "-keyout", `${name}.pem`, "-out", `${name}.crt`, "-days", "30", "-subj", `/O=Deskpet test/CN=${name}`);
  const der = new X509Certificate(readFileSync(at(`${name}.crt`))).raw, [certificate] = parts(der, 0, der.length);
  const [body] = parts(der, certificate.from, certificate.end), fields = parts(der, body.from, body.end);   // version, number, algorithm, issuer, dates, subject, key
  writeFileSync(at(`${name}.dn`), fields[5].whole);
  const [, bits] = parts(der, fields[6].from, fields[6].end);
  writeFileSync(at(`${name}.key`), der.subarray(bits.from + 1, bits.end));
}
const day = (n) => new Date(Date.now() + n * 86400000).toISOString().replace(/[-:T]/g, "").slice(0, 14) + "Z";
function site(name, { host = "localhost", from = -5, to = 5, by = "root", kind = ["ec", "-pkeyopt", "ec_paramgen_curve:prime256v1"] } = {}) {
  openssl("req", "-new", "-newkey", ...kind, "-nodes", "-keyout", `${name}.pem`, "-out", `${name}.csr`, "-subj", `/CN=${name}`);
  writeFileSync(at(`${name}.ext`), `subjectAltName=DNS:${host}\nbasicConstraints=CA:false\n`);
  openssl("x509", "-req", "-in", `${name}.csr`, "-CA", `${by}.crt`, "-CAkey", `${by}.pem`, "-set_serial", String(Math.floor(Math.random() * 1e9)), "-not_before", day(from), "-not_after", day(to), "-extfile", `${name}.ext`, "-out", `${name}.crt`);
  return { key: readFileSync(at(`${name}.pem`)), cert: readFileSync(at(`${name}.crt`)) };
}

// ---------------------------------------------------------------- websites

const open = [];
const listen = (server) => new Promise((done) => server.listen(0, "localhost", () => (open.push(server), done(server.address().port))));
const LONG = `{"hourly":[${Array.from({ length: 900 }, (_, i) => i % 97).join()}]}`;
const reply = (body) => `HTTP/1.1 200 OK\r\nDate: Tue, 11 May 2027 13:20:00 GMT\r\n\r\n${body}`;
const website = (papers, answer = reply(LONG), more = {}) => listen(createServer({ ...papers, ...more }, (c) => {
  c.on("error", () => {});
  let asked = "";
  c.on("data", (d) => (asked += d).includes("\r\n\r\n") && c.end(asked.startsWith("GET /ask HTTP/1.0\r\nHost: localhost\r\n") ? answer : "HTTP/1.1 400 Bad\r\n\r\n"));
}).on("tlsClientError", () => {}));
// Stands in between, and may change what the website says.
const between = (port, meddle) => listen(plainServer((c) => {
  const s = connect(port, "localhost");
  let count = 0;
  for (const end of [c, s]) end.on("error", () => {}), end.on("close", () => (c.destroy(), s.destroy()));
  c.on("data", (d) => s.write(d));
  s.on("data", (d) => (meddle(d, count, c), (count += d.length)));
}));

const ask = (port, { now = "", by = "root", host = "localhost" } = {}) => new Promise((done) => {
  const start = Date.now();
  execFile(PROGRAM, [host, String(port), "/ask", String(now), at(by)], { timeout: 20000 }, (error, out, notes) => {
    const number = (name) => Number(out.match(new RegExp(`^${name} (-?\\d+)`, "m"))?.[1]);
    done({ result: number("result"), memory: number("memory"), received: number("received"), size: number("answer"), whole: out.includes(LONG), crashed: Boolean(error?.signal), took: Date.now() - start, stack: Number(notes.match(/\d+/)) });
  });
});

const NOT_TRUSTED = 62, WRONG_NAME = 56, EXPIRED = 54, BAD_MAC = 7, HUNG_UP = 31;   // BearSSL's numbers

try {
  root("root");
  root("stranger");
  const good = site("good"), rsa = site("rsa", { kind: ["rsa:2048"] }), other = site("other", { host: "example.com" });
  const wild = site("wild", { host: "*.localhost" });
  const expired = site("expired", { from: -90, to: -3 }), early = site("early", { from: 3, to: 90 }), justNow = site("justNow", { from: 0.4, to: 90 }), fake = site("fake", { by: "stranger" });
  const seconds = Math.floor(Date.now() / 1000), port = await website(good);

  const records = [];
  let rest = Buffer.alloc(0);
  const watched = await between(port, (d, _, c) => {
    rest = Buffer.concat([rest, d]);
    for (; rest.length >= 5 && rest.length >= 5 + rest.readUInt16BE(3); rest = rest.subarray(5 + rest.readUInt16BE(3))) records.push(rest.readUInt16BE(3));
    c.write(d);
  });
  const flipped = await between(port, (d, count, c) => {   // one bit of the answer, near the end
    if (count + d.length > 2500 && count <= 2500) d[2500 - count] ^= 1;
    c.write(d);
  });
  const early2 = await between(port, (d, count, c) => {   // one bit of the greeting
    if (count <= 300 && count + d.length > 300) d[300 - count] ^= 1;
    c.write(d);
  });
  const cut = await between(port, (d, count, c) => (c.write(d.subarray(0, 200)), c.end()));
  const silent = await listen(plainServer((c) => c.on("error", () => {})));
  const nonsense = await listen(plainServer((c) => (c.on("error", () => {}), c.end("HTTP/1.1 400 Bad Request\r\n\r\n"))));

  const [fine, viaWatched, withRsa, aes, wrongName, wildcard, unknown, tooOld, tooOldNoClock, tooNew, sameDay, fakeNoClock, bent, bentGreeting, halved, quiet, odd, modern, ancient, weak] = await Promise.all([
    ask(port), ask(watched), website(rsa).then(ask), website(good, undefined, { ciphers: "ECDHE-ECDSA-AES256-GCM-SHA384", maxVersion: "TLSv1.2" }).then(ask),
    website(other).then(ask), website(wild).then(ask), website(fake).then(ask), website(expired).then(ask), website(expired).then((p) => ask(p, { now: -1 })), website(early).then(ask),
    website(justNow).then(ask), website(fake).then((p) => ask(p, { now: -1 })), ask(flipped), ask(early2), ask(cut), ask(silent), ask(nonsense),
    website(good, undefined, { minVersion: "TLSv1.3" }).then(ask), website(good, undefined, { minVersion: "TLSv1", maxVersion: "TLSv1.1", ciphers: "ALL:@SECLEVEL=0" }).then(ask),
    website(good, undefined, { ciphers: "ECDHE-ECDSA-AES128-SHA", maxVersion: "TLSv1.2" }).then(ask),
  ]);

  expect(fine.result === 0 && fine.whole, "a website that can prove who it is gives its answer, all of it", fine);
  expect(viaWatched.whole && records.length > 5 && Math.max(...records) <= 512 + 64, "it is asked for small pieces, and sends them", records);
  expect(withRsa.whole, "the other common kind of certificate works", withRsa);
  expect(aes.whole, "and the other common cipher", aes);
  expect(fine.memory < 13000, "13 KB of memory is enough", fine);
  expect(wrongName.result === WRONG_NAME && !wrongName.size, "a certificate for another website is refused", wrongName);
  expect(wildcard.result === WRONG_NAME, "and one for its subdomains", wildcard);
  expect(unknown.result === NOT_TRUSTED && !unknown.size, "one that somebody made up is refused", unknown);
  expect(tooOld.result === EXPIRED && tooNew.result === EXPIRED, "one that has run out, or isn't valid yet, is refused", [tooOld, tooNew]);
  expect(sameDay.whole, "though a day either way doesn't matter, as the pet only knows local time", sameDay);
  expect(tooOldNoClock.whole && fakeNoClock.result === NOT_TRUSTED, "without a clock the dates don't count, and everything else still does", [tooOldNoClock, fakeNoClock]);
  expect(bent.result === BAD_MAC && !bent.whole, "an answer changed on the way is refused", bent);
  expect(bentGreeting.result > 0 && !bentGreeting.size, "so is a changed greeting", bentGreeting);
  expect(halved.result === HUNG_UP && !halved.size, "a website that hangs up halfway is no answer", halved);
  expect(quiet.result === HUNG_UP && quiet.took < 6000, "one that says nothing doesn't keep the pet waiting", quiet);
  expect(odd.result > 0 && !odd.size, "one that isn't secure at all is refused", odd);
  expect([modern, ancient, weak].every((r) => r.result > 0 && !r.size && !r.crashed), "and so are versions and ciphers it doesn't speak", [modern, ancient, weak]);
  expect([fine, unknown, bent, halved, odd].every((r) => !r.crashed), "and nothing crashes it");
  console.log(`  memory ${fine.memory} bytes, stack ${fine.stack} bytes on this computer`);
} finally {
  open.forEach((server) => server.close());
  rmSync(HERE, { recursive: true, force: true });
}
console.log(failed ? "SOME CHECKS FAILED" : "all checks passed");
process.exit(failed ? 1 : 0);
