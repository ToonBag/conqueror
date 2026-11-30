// Protocol test for the lobby service (GDD §3.4, §3.4.1, §14.5). Plays clients and a fake dedicated server.
// Start the service first with quick Opens settings:
//   dotnet run --project Backend/LobbyService -- --Lobby:OpensMinPerSide=1 --Lobby:OpensFillSeconds=2 --Lobby:DataDir=<temp> --Urls=http://127.0.0.1:7351
// then:  node Backend/LobbyService/Tests/lobby_test.mjs http://127.0.0.1:7351
const base = process.argv[2] ?? "http://127.0.0.1:7351";
const wsBase = base.replace(/^http/, "ws");
const serverHeaders = { "Content-Type": "application/json", "X-Server-Key": "dev" };
let failures = 0;

function check(cond, what) {
  console.log(`${cond ? "PASS" : "FAIL"}  ${what}`);
  if (!cond) failures++;
}

class Client {
  constructor(name) {
    this.name = name;
    this.msgs = [];
    this.party = null;
    this.invites = new Map();
    this.waiters = [];
  }
  open() {
    return new Promise((resolve, reject) => {
      this.ws = new WebSocket(`${wsBase}/ws?name=${this.name}&build=`);
      this.ws.onmessage = (e) => {
        const m = JSON.parse(e.data);
        this.msgs.push(m);
        if (m.t === "party") this.party = m;
        if (m.t === "invite") this.invites.set(m.invite, m);
        if (m.t === "invite.gone") this.invites.delete(m.invite);
        for (const w of [...this.waiters]) if (w.pred(m)) { this.waiters.splice(this.waiters.indexOf(w), 1); this.msgs.splice(this.msgs.indexOf(m), 1); w.resolve(m); break; }
      };
      this.ws.onopen = () => resolve();
      this.ws.onerror = reject;
    });
  }
  send(o) { this.ws.send(JSON.stringify(o)); }
  wait(pred, ms = 5000, what = "message") {
    const old = this.msgs.find(pred);
    if (old) { this.msgs.splice(this.msgs.indexOf(old), 1); return Promise.resolve(old); }
    return new Promise((resolve, reject) => {
      const w = { pred, resolve };
      this.waiters.push(w);
      setTimeout(() => { const i = this.waiters.indexOf(w); if (i >= 0) { this.waiters.splice(i, 1); reject(new Error(`${this.name}: timed out waiting for ${what}`)); } }, ms);
    });
  }
  clear() { this.msgs = []; }
  close() { this.ws.close(); }
}

const post = async (path, body) => fetch(`${base}${path}`, { method: "POST", headers: serverHeaders, body: JSON.stringify(body) });
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

async function main() {
  const [alpha, bravo, charlie] = [new Client("Alpha"), new Client("Bravo"), new Client("Charlie")];
  for (const c of [alpha, bravo, charlie]) await c.open();
  const welcome = await alpha.wait((m) => m.t === "welcome");
  await alpha.wait((m) => m.t === "party");
  check(alpha.party?.members.length === 1 && alpha.party.leader === alpha.party.members[0].id, "everyone starts leading a party of one");

  // Invite / decline / accept.
  alpha.send({ t: "party.invite", name: "bravo" });
  const inv1 = await bravo.wait((m) => m.t === "invite", 3000, "invite");
  check(inv1.from === "Alpha", "Bravo gets Alpha's invite");
  bravo.send({ t: "party.respond", invite: inv1.invite, accept: false });
  await alpha.wait((m) => m.t === "notice" && /declined/.test(m.text), 3000, "decline notice");
  check(true, "Alpha hears Bravo declined");

  alpha.send({ t: "party.invite", name: "Bravo" });
  const inv2 = await bravo.wait((m) => m.t === "invite");
  bravo.send({ t: "party.respond", invite: inv2.invite, accept: true });
  await alpha.wait((m) => m.t === "party" && m.members.length === 2, 3000, "party of 2");
  await sleep(200);
  check(bravo.party.members.length === 2 && bravo.party.id === alpha.party.id, "Bravo joins Alpha's party");

  bravo.send({ t: "party.invite", name: "Charlie" });
  const err = await bravo.wait((m) => m.t === "notice" && m.level === "error");
  check(/leader/.test(err.text), "only the leader can invite");

  bravo.send({ t: "queue.join", mode: "opens" });
  await bravo.wait((m) => m.t === "notice" && m.level === "error");
  check(true, "only the leader can queue");

  // Kick.
  alpha.send({ t: "party.kick", player: bravo.party.members.find((m) => m.name === "Bravo").id });
  await bravo.wait((m) => m.t === "notice" && /removed/.test(m.text), 3000, "kick notice");
  await sleep(200);
  check(bravo.party.members.length === 1 && alpha.party.members.length === 1, "kick puts Bravo back on his own");

  // Leader leaving disbands.
  alpha.send({ t: "party.invite", name: "Bravo" });
  bravo.send({ t: "party.respond", invite: (await bravo.wait((m) => m.t === "invite")).invite, accept: true });
  alpha.send({ t: "party.invite", name: "Charlie" });
  charlie.send({ t: "party.respond", invite: (await charlie.wait((m) => m.t === "invite")).invite, accept: true });
  await alpha.wait((m) => m.t === "party" && m.members.length === 3, 3000, "party of 3");
  alpha.send({ t: "party.leave" });
  await bravo.wait((m) => m.t === "notice" && /disbanded/.test(m.text), 3000, "disband notice");
  await sleep(200);
  check(bravo.party.members.length === 1 && charlie.party.members.length === 1 && bravo.party.id !== charlie.party.id, "leader leaving disbands the party");

  // Ranked party size limit and regiment refusal.
  charlie.send({ t: "queue.join", mode: "regiment" });
  check(/Regiment/.test((await charlie.wait((m) => m.t === "notice" && m.level === "error")).text), "regiment queue refused until M3");

  // Matchmaking: party (Alpha+Bravo) vs Charlie in Opens with min 1 per side, fill 2 s, no server yet.
  alpha.send({ t: "party.invite", name: "Bravo" });
  bravo.send({ t: "party.respond", invite: (await bravo.wait((m) => m.t === "invite")).invite, accept: true });
  await alpha.wait((m) => m.t === "party" && m.members.length === 2);
  alpha.send({ t: "queue.join", mode: "opens" });
  charlie.send({ t: "queue.join", mode: "opens" });
  await charlie.wait((m) => m.t === "party" && m.queue?.state === "waiting_server", 6000, "waiting_server");
  check(true, "queue says waiting for a server when none is free");

  // A server registers; the match forms; the server gets the assignment.
  const reg = await (await post("/servers/register", { port: 17777, build: "" })).json();
  check(!!reg.server, "server registers");
  await charlie.wait((m) => m.t === "party" && m.queue?.state === "found", 4000, "found");
  const hb = await (await post("/servers/heartbeat", { server: reg.server })).json();
  const a = hb.assignment;
  check(a && a.players.length === 3 && a.perSide === 2, "server gets the assignment (3 players, 2 per side)");
  const teamOf = (n) => a.players.find((p) => p.name === n).team;
  check(teamOf("Alpha") === teamOf("Bravo") && teamOf("Charlie") !== teamOf("Alpha"), "the party is on one team");

  // Server ready → players are sent.
  check((await post("/servers/ready", { server: reg.server, match: a.match })).ok, "server reports ready");
  const mAlpha = await alpha.wait((m) => m.t === "match", 3000, "match");
  const mCharlie = await charlie.wait((m) => m.t === "match", 3000, "match");
  check(mAlpha.address === "127.0.0.1:17777" && mAlpha.ticket === a.players.find((p) => p.name === "Alpha").ticket, "Alpha gets the address and own ticket");
  check(mCharlie.ticket !== mAlpha.ticket, "tickets are per player");
  await sleep(200);
  check(alpha.party.queue === null && alpha.party.members.every((m) => m.status === "In match"), "party shows In match, queue over");

  // Finished → back in lobby.
  check((await post("/servers/finished", { server: reg.server, match: a.match })).ok, "server reports finished");
  await sleep(300);
  check(alpha.party.members.every((m) => m.status === "In lobby"), "players back In lobby");

  // Called-off match: party leaves during forming → others go back to the queue.
  alpha.send({ t: "queue.join", mode: "opens" });
  charlie.send({ t: "queue.join", mode: "opens" });
  await charlie.wait((m) => m.t === "party" && m.queue?.state === "found", 6000, "found again");
  bravo.send({ t: "party.leave" });
  await charlie.wait((m) => m.t === "notice" && /Back in the queue/.test(m.text), 3000, "requeue notice");
  check(true, "a party change during forming calls the match off and requeues the rest");
  const hb2 = await (await post("/servers/heartbeat", { server: reg.server })).json();
  // Charlie alone + Alpha (now solo, queue cancelled) => Charlie keeps searching; the server may be idle.
  check(hb2.assignment === null || hb2.assignment.players.every((p) => p.name !== "Bravo"), "the server's old assignment is gone");

  // Map preferences (§3.4.1): different asked-for maps never meet; "any" joins either.
  check(Array.isArray(welcome.maps) && welcome.maps.includes("/Game/Maps/Farmstead"), "welcome lists the map pool");
  check(new Set(welcome.maps).size === welcome.maps.length, "the map pool has no duplicates");
  if (charlie.party.queue) {
    charlie.send({ t: "queue.leave" });
    await charlie.wait((m) => m.t === "party" && m.queue === null, 3000, "Charlie out of the queue");
  }
  charlie.send({ t: "queue.join", mode: "opens", map: "/Game/Maps/Nowhere" });
  check(/Unknown map/.test((await charlie.wait((m) => m.t === "notice" && m.level === "error")).text), "an unknown map is refused");
  charlie.send({ t: "queue.join", mode: "opens", map: "/Game/Maps/Farmstead" });
  await charlie.wait((m) => m.t === "party" && m.queue?.map === "/Game/Maps/Farmstead", 3000, "Charlie queued for Farmstead");
  bravo.send({ t: "queue.join", mode: "opens", map: "/Game/Maps/SmallHouse" });
  await bravo.wait((m) => m.t === "party" && m.queue?.map === "/Game/Maps/SmallHouse", 3000, "Bravo queued for Small House");
  await sleep(3500);
  check(charlie.party.queue?.state === "searching" && bravo.party.queue?.state === "searching", "parties asking for different maps are not matched");
  alpha.clear(); // drop the "found" party update left over from the called-off match
  alpha.send({ t: "queue.join", mode: "opens", map: "any" });
  await alpha.wait((m) => m.t === "party" && m.queue?.state === "found", 6000, "Alpha found");
  const hb3 = await (await post("/servers/heartbeat", { server: reg.server })).json();
  const names3 = hb3.assignment?.players.map((p) => p.name).sort().join(",");
  check(hb3.assignment?.map === "/Game/Maps/Farmstead" && names3 === "Alpha,Charlie", "an any-map party joins the longest-waiting party's map");
  check(bravo.party.queue?.state === "searching", "the Small House party keeps searching");
  await post("/servers/ready", { server: reg.server, match: hb3.assignment.match });
  check((await alpha.wait((m) => m.t === "match", 3000, "map match")).map === "/Game/Maps/Farmstead", "players are told the map");
  check((await post("/servers/finished", { server: reg.server, match: hb3.assignment.match })).ok, "map match finished");
  bravo.send({ t: "queue.leave" });

  const bad = await fetch(`${base}/servers/heartbeat`, { method: "POST", headers: { "Content-Type": "application/json", "X-Server-Key": "nope" }, body: "{}" });
  check(bad.status === 403, "server endpoints need the server key");

  for (const c of [alpha, bravo, charlie]) c.close();
  console.log(failures ? `${failures} FAILED` : "ALL PASSED");
  process.exit(failures ? 1 : 0);
}

main().catch((e) => { console.error(e); process.exit(1); });
