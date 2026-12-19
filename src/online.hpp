// The global leaderboard (added in 1.5.0). Optional: the game works the same with no connection.
// Scores go to a small web service (a Supabase edge function, see docs/ONLINE.md) that checks them and keeps
// the board. The same board is shown on the website and in the Neon Rift README.
// Every request runs on its own thread, so the game never waits on the network.
#pragma once
#include <string>
#include <vector>

namespace online {

struct Entry {
    std::string name, difficulty, ship;
    long long score = 0;
    int wave = 0;
};

enum Status { ST_IDLE, ST_LOADING, ST_OK, ST_OFFLINE };

struct Run {
    std::string name, difficulty, ship, platform, version;
    long long score = 0;
    int wave = 0, seconds = 0;
};

void submit(const Run &r);  // send a finished run; the result shows up in submitStatus() / lastRank()
void refresh();             // fetch the top 10 again (skipped if a fetch is already running)

// Snapshots, safe to call every frame.
Status boardStatus();
std::vector<Entry> board();
Status submitStatus();
int lastRank();             // global rank of the last submitted run, 0 if unknown
std::string lastReason();   // why the last submit was refused, empty if it wasn't

std::string randomPilotName();       // "NEON FOX 42"
std::string cleanName(const std::string &s);  // A-Z, 0-9 and spaces, 3 to 14 characters, or "" if not usable

// For the self-test (--check-online): SHA-256 / HMAC against known answers.
bool selfTest();

}  // namespace online
