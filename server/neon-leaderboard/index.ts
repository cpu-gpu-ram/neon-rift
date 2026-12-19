// Neon Rift global leaderboard.
//   GET  ?format=json (default)  top scores as JSON, one row per pilot name (their best)
//   GET  ?format=svg             the same board as an image, for the README and the website
//   GET  ?format=txt             tab-separated rows, for the game
//   POST {name, score, wave, difficulty, ship, seconds, platform, version, sig}  submit a run
// Basic checks only (a determined cheater can still fake a score): a signature, sane ranges,
// score and time plausible for the wave reached, and a rate limit per IP.
import { createClient } from "npm:@supabase/supabase-js@2";

const db = createClient(Deno.env.get("SUPABASE_URL")!, Deno.env.get("SUPABASE_SERVICE_ROLE_KEY")!);
// Shared with the game (src/online.cpp). Not a real secret: it only stops casual hand-made requests.
const GAME_KEY = "neon-rift-board-v1:7f3c9a51d2e84b06";
const CORS = { "Access-Control-Allow-Origin": "*", "Access-Control-Allow-Headers": "content-type", "Access-Control-Allow-Methods": "GET, POST, OPTIONS" };

// Plausibility limits. Measured 2026-12-19: the god-mode test bot on ULTRA-OVERLOAD (score x3) took 14-28 s per
// wave and scored about 2,300 points a second, 4,700 x wave^2. The limits leave 5-8x headroom for skilled
// players, big combos and plugin difficulties up to x5.
const MAX_WAVE = 500;
const MIN_SECONDS_PER_WAVE = 8;          // seconds >= (wave - 1) * 8
const MAX_POINTS_PER_SECOND = 20000;
const MAX_POINTS_PER_WAVE_SQ = 40000;    // score <= 40,000 x wave^2 + 50,000
const RATE_SECONDS = 20;                 // one submit per IP per 20 s
const DAILY_LIMIT = 60;                  // and at most 60 a day

const json = (o: unknown, status = 200) =>
  new Response(JSON.stringify(o), { status, headers: { ...CORS, "Content-Type": "application/json", "Cache-Control": "no-store" } });

async function hex(algo: "SHA-256", data: string) {
  const b = await crypto.subtle.digest(algo, new TextEncoder().encode(data));
  return [...new Uint8Array(b)].map((x) => x.toString(16).padStart(2, "0")).join("");
}
async function hmac(msg: string) {
  const k = await crypto.subtle.importKey("raw", new TextEncoder().encode(GAME_KEY), { name: "HMAC", hash: "SHA-256" }, false, ["sign"]);
  const s = await crypto.subtle.sign("HMAC", k, new TextEncoder().encode(msg));
  return [...new Uint8Array(s)].map((x) => x.toString(16).padStart(2, "0")).join("");
}

async function top(limit: number) {
  const { data, error } = await db.from("neon_scores").select("name,score,wave,difficulty,ship,platform,created_at")
    .order("score", { ascending: false }).limit(500);
  if (error) throw error;
  const seen = new Set<string>(), out: typeof data = [];
  for (const r of data ?? []) {
    if (seen.has(r.name)) continue;
    seen.add(r.name); out.push(r);
    if (out.length >= limit) break;
  }
  return out;
}

const esc = (s: string) => s.replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]!));
const commas = (n: number) => n.toString().replace(/\B(?=(\d{3})+(?!\d))/g, ",");

function svg(rows: Awaited<ReturnType<typeof top>>) {
  const W = 640, rowH = 34, H = 96 + Math.max(1, rows.length) * rowH + 24;
  const rc = ["#ffe14d", "#36f1ff", "#ff4fd8", "#5dff8a", "#b06bff"];
  let body = "";
  if (!rows.length) body = `<text x="${W / 2}" y="130" text-anchor="middle" fill="#ffe14d" font-size="18">NO SCORES YET - BE THE FIRST</text>`;
  rows.forEach((r, i) => {
    const y = 120 + i * rowH, c = rc[i] ?? "#cfd8ff";
    body += `<text x="28" y="${y}" fill="${c}" font-size="18">${i + 1}</text>`
      + `<text x="64" y="${y}" fill="#ffffff" font-size="18">${esc(r.name)}</text>`
      + `<text x="380" y="${y}" fill="#ffffff" font-size="18" text-anchor="end">${commas(Number(r.score))}</text>`
      + `<text x="460" y="${y}" fill="#36f1ff" font-size="16" text-anchor="end">W${r.wave}</text>`
      + `<text x="480" y="${y}" fill="#9aa4c7" font-size="13">${esc(r.difficulty)} · ${esc(r.ship)}</text>`;
  });
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${W}" height="${H}" viewBox="0 0 ${W} ${H}" font-family="Consolas,Menlo,monospace">`
    + `<rect width="${W}" height="${H}" fill="#0b0d1a"/><rect x="1" y="1" width="${W - 2}" height="${H - 2}" fill="none" stroke="#ff4fd8"/>`
    + `<text x="28" y="44" fill="#ff4fd8" font-size="26" font-weight="bold">NEON RIFT · WORLD BOARD</text>`
    + `<text x="28" y="70" fill="#9aa4c7" font-size="13">Live from the game. Updated ${new Date().toISOString().slice(0, 16).replace("T", " ")} UTC</text>`
    + `<line x1="20" y1="84" x2="${W - 20}" y2="84" stroke="#2a2f55"/>${body}</svg>`;
}

Deno.serve(async (req) => {
  if (req.method === "OPTIONS") return new Response(null, { headers: CORS });
  const url = new URL(req.url);
  try {
    if (req.method === "GET") {
      const limit = Math.min(50, Math.max(1, Number(url.searchParams.get("limit") ?? 10) || 10));
      const rows = await top(limit);
      if (url.searchParams.get("format") === "svg")
        return new Response(svg(rows), { headers: { ...CORS, "Content-Type": "image/svg+xml; charset=utf-8", "Cache-Control": "no-cache, max-age=0" } });
      if (url.searchParams.get("format") === "txt")
        return new Response(rows.map((r) => [r.name, r.score, r.wave, r.difficulty, r.ship].join("\t")).join("\n"),
          { headers: { ...CORS, "Content-Type": "text/plain; charset=utf-8", "Cache-Control": "no-store" } });
      return json({ scores: rows });
    }
    if (req.method !== "POST") return json({ error: "method" }, 405);

    const b = await req.json().catch(() => null);
    if (!b) return json({ ok: false, reason: "bad json" }, 400);
    const name = String(b.name ?? "").toUpperCase().trim();
    const score = Math.floor(Number(b.score)), wave = Math.floor(Number(b.wave)), seconds = Math.floor(Number(b.seconds));
    const difficulty = String(b.difficulty ?? "").slice(0, 24), ship = String(b.ship ?? "").slice(0, 24);
    const platform = String(b.platform ?? "").slice(0, 12), version = String(b.version ?? "").slice(0, 12);
    const msg = [name, score, wave, difficulty, ship, seconds, platform, version].join("|");
    if (String(b.sig ?? "") !== await hmac(msg)) return json({ ok: false, reason: "signature" }, 403);
    if (!/^[A-Z0-9 ]{3,14}$/.test(name)) return json({ ok: false, reason: "name" }, 400);
    if (!(score > 0 && wave >= 1 && wave <= MAX_WAVE && seconds > 0)) return json({ ok: false, reason: "range" }, 400);
    if (seconds < (wave - 1) * MIN_SECONDS_PER_WAVE) return json({ ok: false, reason: "too fast" }, 400);
    if (score > seconds * MAX_POINTS_PER_SECOND || score > MAX_POINTS_PER_WAVE_SQ * wave * wave + 50000)
      return json({ ok: false, reason: "implausible score" }, 400);

    const ip = (req.headers.get("x-forwarded-for") ?? "").split(",")[0].trim() || "unknown";
    const ip_hash = (await hex("SHA-256", "nr|" + ip)).slice(0, 32);
    const since = new Date(Date.now() - 86400e3).toISOString();
    const { data: recent } = await db.from("neon_scores").select("created_at").eq("ip_hash", ip_hash)
      .gte("created_at", since).order("created_at", { ascending: false }).limit(DAILY_LIMIT);
    if (recent && recent.length >= DAILY_LIMIT) return json({ ok: false, reason: "daily limit" }, 429);
    if (recent?.[0] && Date.now() - Date.parse(recent[0].created_at) < RATE_SECONDS * 1000) return json({ ok: false, reason: "slow down" }, 429);

    const { error } = await db.from("neon_scores").insert({ name, score, wave, difficulty, ship, seconds, platform, version, ip_hash });
    if (error) throw error;
    const { count } = await db.from("neon_scores").select("id", { count: "exact", head: true }).gt("score", score);
    return json({ ok: true, rank: (count ?? 0) + 1 });
  } catch (e) {
    return json({ ok: false, reason: "server" }, 500);
  }
});
