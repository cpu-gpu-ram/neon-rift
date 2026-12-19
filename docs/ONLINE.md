# The world board (1.5.0)

An optional global leaderboard. The game is still fully playable with no connection, and the board can be switched off
on the world board screen (title → WORLD → ONLINE: OFF), after which the game makes no network requests at all.

## Where you see it

- **In the game:** title screen → **WORLD**. Top 10, your own name highlighted. The game-over screen shows the run's world rank.
- **On the website and in this README:** a live image, `…/neon-leaderboard?format=svg`. The website's Neon Rift page shows
  this README, so the board appears there too.

## How it works

```
game (src/online.cpp) ──HTTPS──▶ Supabase edge function "neon-leaderboard" ──▶ table public.neon_scores
                                  (server/neon-leaderboard/index.ts)
```

- Service URL: `https://jqserahvqwrqwwrhyllv.supabase.co/functions/v1/neon-leaderboard`
  - `GET` → JSON top 10 (`?limit=` up to 50), `?format=txt` for the game, `?format=svg` for the image.
  - `POST` → submit a finished run.
- The table has row-level security on and **no policies**: nobody can read or write it directly with the public key.
  Only the function (service role) touches it. The board shows each pilot name once, with their best run.
- **Which runs are sent:** normal runs that started at wave 1, when they end. Not the Daily Rift (its rules change the
  scoring), not tests, not god mode, not `--wave N` runs.
- **Pilot name:** random the first time ("NEON FOX 42"), saved in the settings file as `pilot=`. Change it on the world
  board screen: TYPE NAME (keyboard) or RANDOM NAME. 3 to 14 letters, numbers and spaces.
- **Requests never block the game:** each one runs on its own thread. Desktop Linux uses the `curl` command, Windows uses
  WinHTTP (built in), Android uses `MainActivity.httpRequest` (Java, called through JNI). That is why the Android app now
  has the INTERNET permission.

## Checks against fake scores

Basic ones. Anyone determined can still fake a score (the game is open source, so the signing key is public); these stop
casual hand-made requests and obviously impossible numbers.

| Check | Rule |
|---|---|
| Signature | HMAC-SHA256 over the run's fields with the key shared by the game and the function |
| Name | `A-Z 0-9` and spaces, 3 to 14 characters |
| Time | at least 8 seconds per wave reached: `seconds >= (wave - 1) * 8` |
| Score speed | at most 20,000 points a second |
| Score for the wave | at most `40,000 × wave² + 50,000` |
| Rate limit | one submit per 20 s per IP, 60 a day (IPs are stored only as a hash) |

Measured 2026-12-19 to set the limits: the god-mode bot on ULTRA-OVERLOAD (score x3) took 14 to 28 s per wave and scored
about 2,300 points a second, 4,700 × wave². The limits leave 5 to 8 times that, for skilled players, x20 combos and plugin
difficulties up to score x5. If a real run is ever refused, raise the numbers at the top of the function.

**Removing a cheated score:** in Supabase, `delete from public.neon_scores where name = 'NAME';`

## Changing the service

Edit `server/neon-leaderboard/index.ts` and redeploy it as the `neon-leaderboard` edge function with JWT verification
**off** (the game has no Supabase login). If you change `GAME_KEY`, change it in `src/online.cpp` too, or every submit
fails with `signature`. `./neon_rift --check-online` tests the game's SHA-256/HMAC code.
